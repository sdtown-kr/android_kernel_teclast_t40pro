/* SPDX-License-Identifier: GPL-2.0 */
#ifndef __AW87XXX_PA_H__
#define __AW87XXX_PA_H__

enum aw87xxx_scene {
	AW87XXX_SCENE_OFF,
	AW87XXX_SCENE_MUSIC,
	AW87XXX_SCENE_VOICE,
	AW87XXX_SCENE_FM,
	AW87XXX_SCENE_RCV,
	AW87XXX_SCENE_MAX,
};

#define AW87XXX_CHANNELS	4

#ifdef CONFIG_SND_SOC_AW87XXX_PA
int aw87xxx_audio_scene_load(unsigned int scene, unsigned int channel);
#else
static inline int aw87xxx_audio_scene_load(unsigned int scene,
					   unsigned int channel)
{
	return -ENODEV;
}
#endif

#endif
