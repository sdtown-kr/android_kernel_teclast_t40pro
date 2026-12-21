# Kernel for the Teclast T40 Pro (T1A1, Unisoc T618 / ums512)

> **⚠️ ONLY for tablets with the ID T1A1.** A kernel, recovery or ROM built from this source can be installed only on a device whose ID is T1A1. On a device made or sold under any other ID, it may cause malfunctions such as a display that does not work. We take no responsibility for any problem that comes from not having read and understood this notice.
>
> **⚠️ ID가 T1A1인 기기 전용.** ID가 T1A1인 기기에서만 설치 가능하며, 다른 ID로 생산, 판매된 기기에 설치 시 화면 작동 불능 등 오작동이 발생될 수 있습니다. 해당 내용을 숙지하지 않아 발생되는 문제는 책임지지 않습니다.

ROM and recovery downloads / 롬과 리커버리: https://github.com/sdtown-kr/Teclast-T40Pro-T1A1-LineageOS-24-Unofficial-ROM

Source of the kernel and of the Unisoc kernel modules shipped in the unofficial LineageOS 24 build and the TWRP recovery for this tablet. (비공식 LineageOS 24 롬과 TWRP에 들어간 커널과 모듈의 소스입니다.)

- Kernel version: `4.14.357-openela+`
- Configuration: `arch/arm64/configs/t40pro_defconfig`
- External modules (Wi-Fi, Bluetooth, FM, camera, GPU, VDSP): `unisoc-modules/`

## Build

Host: Ubuntu 18.04 or newer (`build-essential bc bison flex libssl-dev python3`; tested in an Ubuntu 18.04 container).

Compilers, from AOSP tag `android-11.0.0_r29`:

| Variable | Project on android.googlesource.com | Folder |
|---|---|---|
| `CLANG` | `platform/prebuilts/clang/host/linux-x86` | `clang-r383902b` |
| `GCC64` | `platform/prebuilts/gcc/linux-x86/aarch64/aarch64-linux-android-4.9` | (root) |
| `GCC32` | `platform/prebuilts/gcc/linux-x86/arm/arm-linux-androideabi-4.9` | (root) |

```bash
CLANG=/path/clang-r383902b GCC64=/path/aarch64-linux-android-4.9 GCC32=/path/arm-linux-androideabi-4.9 ./build-t40pro.sh /path/out
```

The result is `out/arch/arm64/boot/Image` and `out/modules/*.ko`. The ROM ships the modules without debug information (`llvm-strip --strip-debug`), in the `socko` partition.

## Where the code comes from

- Linux 4.14 LTS, continued by OpenELA, and the Android common kernel 4.14
- https://github.com/HamelinPorts/android_kernel_samsung_gta8 (4.14.357 base, BPF backports)
- https://github.com/Hadenix/android_kernel_realme_ums512 (Unisoc ums512 platform code)
- https://github.com/sprd-oss-devs/android_kernel_realme_ums512-modules (Unisoc modules)
- https://github.com/deadman96385/android_kernel_teclast_sharkl5Pro, https://github.com/rtyutechstudio/android_kernel_EEBBK_P21H180 and https://github.com/Mashopy/android_kernel_alldocube_ums512 (reference and single drivers)

Changes for the T40 Pro include 5 GHz Wi-Fi in the sc2355 driver, the Type-C port mode attribute, charger detection (keeping a wall charger's current when USB is re-bound, re-reading the charger type), a crash in the VDSP module's cleanup, and EROFS support.

The VL53L0 distance sensor driver was left out: the tablet has no such sensor.

The device tree blobs of the ROM are the ones of the stock firmware; Teclast has not published their source.

## License

GPL-2.0, see `COPYING` and the header of each file. Some files are also under other licenses, as their headers say.
