// SPDX-License-Identifier: GPL-2.0
/*
 * Awinic AW87xxx (AW87519/AW87359 class) smart K speaker amplifiers
 *
 * The amplifiers have no DAI: the sound card selects a scene and the driver
 * writes the matching register list, read from
 * aw87xxx_pid_<chip id>_<scene>_<channel>.bin ({ u8 reg, u8 val } pairs).
 */
#include <linux/delay.h>
#include <linux/firmware.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/slab.h>
#include <linux/workqueue.h>

#include "aw87xxx_pa.h"

#define AW87XXX_REG_CHIPID	0x00
#define AW87XXX_SOFT_RESET	0xaa
#define AW87XXX_IO_RETRIES	5
#define AW87XXX_LOAD_RETRIES	12
#define AW87XXX_LOAD_DELAY	msecs_to_jiffies(5000)

static const char * const aw87xxx_scene_name[AW87XXX_SCENE_MAX] = {
	[AW87XXX_SCENE_OFF] = "off",
	[AW87XXX_SCENE_MUSIC] = "music",
	[AW87XXX_SCENE_VOICE] = "voice",
	[AW87XXX_SCENE_FM] = "fm",
	[AW87XXX_SCENE_RCV] = "rcv",
};

struct aw87xxx {
	struct i2c_client *client;
	struct list_head list;
	struct delayed_work load_work;
	u32 channel;
	u8 chipid;
	int retries;
	int scene;
	struct {
		u8 *data;
		size_t len;
	} cfg[AW87XXX_SCENE_MAX];
};

static LIST_HEAD(aw87xxx_list);
/* protects the list, the scene tables and the register sequences */
static DEFINE_MUTEX(aw87xxx_lock);

static int aw87xxx_write(struct aw87xxx *aw, u8 reg, u8 val)
{
	int i, ret = -EIO;

	for (i = 0; i < AW87XXX_IO_RETRIES; i++) {
		ret = i2c_smbus_write_byte_data(aw->client, reg, val);
		if (ret >= 0)
			return 0;
		usleep_range(2000, 2500);
	}
	dev_err(&aw->client->dev, "write 0x%02x failed: %d\n", reg, ret);
	return ret;
}

static int aw87xxx_apply(struct aw87xxx *aw, int scene)
{
	size_t i;
	int ret;

	if (!aw->cfg[scene].data)
		return -EAGAIN;

	for (i = 0; i + 1 < aw->cfg[scene].len; i += 2) {
		ret = aw87xxx_write(aw, aw->cfg[scene].data[i],
				    aw->cfg[scene].data[i + 1]);
		if (ret)
			return ret;
	}
	return 0;
}

/* May sleep. Called from the machine driver's speaker hook. */
int aw87xxx_audio_scene_load(unsigned int scene, unsigned int channel)
{
	struct aw87xxx *aw;
	int ret = -ENODEV;

	if (scene >= AW87XXX_SCENE_MAX)
		return -EINVAL;

	mutex_lock(&aw87xxx_lock);
	list_for_each_entry(aw, &aw87xxx_list, list) {
		if (aw->channel != channel)
			continue;
		aw->scene = scene;
		ret = aw87xxx_apply(aw, scene);
		/* not loaded yet: the load work applies it later */
		if (ret == -EAGAIN)
			ret = 0;
		break;
	}
	mutex_unlock(&aw87xxx_lock);

	return ret;
}
EXPORT_SYMBOL_GPL(aw87xxx_audio_scene_load);

static void aw87xxx_load_work(struct work_struct *work)
{
	struct aw87xxx *aw = container_of(to_delayed_work(work),
					  struct aw87xxx, load_work);
	struct device *dev = &aw->client->dev;
	const struct firmware *fw;
	bool missing = false;
	char name[48];
	u8 *data;
	int i;

	for (i = 0; i < AW87XXX_SCENE_MAX; i++) {
		if (aw->cfg[i].data)
			continue;

		snprintf(name, sizeof(name), "aw87xxx_pid_%02x_%s_%u.bin",
			 aw->chipid, aw87xxx_scene_name[i], aw->channel);
		if (request_firmware(&fw, name, dev)) {
			missing = true;
			continue;
		}
		data = devm_kmemdup(dev, fw->data, fw->size, GFP_KERNEL);
		if (data) {
			mutex_lock(&aw87xxx_lock);
			aw->cfg[i].len = fw->size;
			aw->cfg[i].data = data;
			if (aw->scene == i)
				aw87xxx_apply(aw, i);
			mutex_unlock(&aw87xxx_lock);
		}
		release_firmware(fw);
	}

	if (!missing)
		dev_info(dev, "scene tables loaded\n");
	else if (++aw->retries < AW87XXX_LOAD_RETRIES)
		schedule_delayed_work(&aw->load_work, AW87XXX_LOAD_DELAY);
	else
		dev_warn(dev, "some scene tables are missing\n");
}

static int aw87xxx_probe(struct i2c_client *client,
			 const struct i2c_device_id *id)
{
	struct aw87xxx *aw;
	int i, ret = -ENODEV;

	aw = devm_kzalloc(&client->dev, sizeof(*aw), GFP_KERNEL);
	if (!aw)
		return -ENOMEM;

	for (i = 0; i < AW87XXX_IO_RETRIES; i++) {
		ret = i2c_smbus_read_byte_data(client, AW87XXX_REG_CHIPID);
		if (ret >= 0)
			break;
		usleep_range(2000, 2500);
	}
	if (ret < 0) {
		dev_err(&client->dev, "no chip id: %d\n", ret);
		return ret;
	}

	aw->client = client;
	aw->chipid = ret;
	aw->scene = AW87XXX_SCENE_OFF;
	of_property_read_u32(client->dev.of_node, "pa-channel", &aw->channel);
	INIT_DELAYED_WORK(&aw->load_work, aw87xxx_load_work);
	i2c_set_clientdata(client, aw);

	aw87xxx_write(aw, AW87XXX_REG_CHIPID, AW87XXX_SOFT_RESET);

	mutex_lock(&aw87xxx_lock);
	list_add_tail(&aw->list, &aw87xxx_list);
	mutex_unlock(&aw87xxx_lock);

	/* the tables are on the vendor partition, which is mounted later */
	schedule_delayed_work(&aw->load_work, AW87XXX_LOAD_DELAY);

	dev_info(&client->dev, "chip id 0x%02x, channel %u\n",
		 aw->chipid, aw->channel);
	return 0;
}

static int aw87xxx_remove(struct i2c_client *client)
{
	struct aw87xxx *aw = i2c_get_clientdata(client);

	cancel_delayed_work_sync(&aw->load_work);
	mutex_lock(&aw87xxx_lock);
	list_del(&aw->list);
	aw87xxx_apply(aw, AW87XXX_SCENE_OFF);
	mutex_unlock(&aw87xxx_lock);
	return 0;
}

static void aw87xxx_shutdown(struct i2c_client *client)
{
	struct aw87xxx *aw = i2c_get_clientdata(client);

	cancel_delayed_work_sync(&aw->load_work);
	mutex_lock(&aw87xxx_lock);
	aw87xxx_apply(aw, AW87XXX_SCENE_OFF);
	mutex_unlock(&aw87xxx_lock);
}

static const struct i2c_device_id aw87xxx_id[] = {
	{ "aw87xxx_pa", 0 },
	{ }
};
MODULE_DEVICE_TABLE(i2c, aw87xxx_id);

static const struct of_device_id aw87xxx_of_match[] = {
	{ .compatible = "awinic,aw87xxx_pa" },
	{ }
};
MODULE_DEVICE_TABLE(of, aw87xxx_of_match);

static struct i2c_driver aw87xxx_driver = {
	.driver = {
		.name = "aw87xxx_pa",
		.of_match_table = aw87xxx_of_match,
	},
	.probe = aw87xxx_probe,
	.remove = aw87xxx_remove,
	.shutdown = aw87xxx_shutdown,
	.id_table = aw87xxx_id,
};
module_i2c_driver(aw87xxx_driver);

MODULE_DESCRIPTION("Awinic AW87xxx speaker amplifier scenes");
MODULE_LICENSE("GPL v2");
