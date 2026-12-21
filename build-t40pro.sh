#!/bin/bash
# Builds the T40 Pro kernel and the Unisoc modules from this tree alone. See README.md.
#   CLANG=<clang-r383902b> GCC64=<aarch64-linux-android-4.9> GCC32=<arm-linux-androideabi-4.9> ./build-t40pro.sh [output folder]
set -e
S=$(cd "$(dirname "$0")" && pwd); O=$(realpath -m "${1:-$S/../out-t40pro}")
for v in CLANG GCC64 GCC32; do [ -d "${!v}/bin" ] || { echo "set $v to the toolchain folder (see README.md)"; exit 1; }; done
export PATH=$CLANG/bin:$GCC64/bin:$GCC32/bin:$PATH
export BSP_BUILD_FAMILY=sharkl5Pro BSP_BUILD_ANDROID_OS=y BSP_BUILD_VARIANT=user BSP_BOARD_NAME=ums512_1h10
export BSP_BOARD_CAMERA_MODULE_ISP_VERSION=isp2.6 BSP_BOARD_CAMERA_MODULE_ISP_ADAPT_VERSION=sharkl5pro BSP_BOARD_CAMERA_MODULE_CSI_VERSION=receiver_r3p0
export BSP_BOARD_CAMERA_MODULE_CPP_VERSION=lite_r6p0 BSP_BOARD_CAMERA_MODULE_FD_VERSION=fd2.0 BSP_BOARD_CAMERA_MODULE_DVFS=sharkl5pro BSP_BOARD_CAMERA_MODULE_VDSP_DEVICE=Cadence
export BSP_BOARD_WLAN_DEVICE=sc2355 BSP_BOARD_UNISOC_WCN_SOCKET=sdio
# LOCALVERSION: the shipped modules carry "4.14.357-openela+", whatever git tag is checked out
K=(ARCH=arm64 LOCALVERSION=+ LLVM=1 LLVM_IAS=0 CC=clang LD=ld.lld AR=llvm-ar NM=llvm-nm OBJCOPY=llvm-objcopy OBJDUMP=llvm-objdump STRIP=llvm-strip
   HOSTCC=gcc HOSTLD=ld CLANG_TRIPLE=aarch64-linux-gnu- CROSS_COMPILE=aarch64-linux-android- CROSS_COMPILE_ARM32=arm-linux-androideabi-)
J=${JOBS:-$(nproc)}; mkdir -p "$O/modules"
make -C "$S" O="$O" "${K[@]}" t40pro_defconfig
make -C "$S" O="$O" "${K[@]}" -j"$J" Image modules
# the modules are built in a copy, so that this tree stays clean
B=$O/unisoc-modules; rm -rf "$B"; cp -a "$S/unisoc-modules" "$B"
for m in common/camera/mmdvfs common/camera/flash/flash_drv common/camera/flash/ocp8137 common/camera/sensor common/camera/core common/camera/cpp common/camera/fd \
         kernel4.14/npu/vdsp kernel4.14/gpu/gondul/mali kernel4.14/wcn/wlan kernel4.14/wcn/bluetooth/driver kernel4.14/wcn/fm/driver kernel4.14/input/misc/tcs3430; do
  echo "== $m"
  make -C "$S" O="$O" "${K[@]}" KCFLAGS=-Wno-typedef-redefinition M="$B/$m" KBUILD_EXTRA_SYMBOLS="$(find "$B" -name Module.symvers | tr '\n' ' ')" -j"$J" modules
done
find "$B" -name '*.ko' -exec cp -t "$O/modules" {} +
echo "Image: $O/arch/arm64/boot/Image"; echo "Modules: $O/modules"
