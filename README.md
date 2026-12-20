# HakiOS on Xiaomi 17 Pro (pandora, SM8850) — ios-hyper `pandora` branch

> 在**小米 17 Pro**（代号 *pandora*，骁龙 8 至尊版 Gen 5 / SM8850，Adreno 840）上跑 **HakiOS** —— iOS 27 用户态 +
> HakiOS XNU 内核，和 HyperOS 共存。用**官方 [xnu-uefi](https://github.com/oosexgang/xnu-uefi) 0.8.0 UEFI loader +
> OpenDuet** 从手机自己的 UFS 分区引导，不用 popsicle 的启动菜单。

本项目把 HakiOS 移植到小米 17 Pro（pandora）。

## 来处

从上游 [ios-hyper](https://github.com/melvincarroz/ios-hyper) 移植而来（本仓库是它的 `pandora` 分支）。上游的 HakiOS
移植面向小米 17 Pro Max（*popsicle*），我们基于它移植到小米 17 Pro（*pandora*，SM8850）。

## 当前状态（2026-12-20）

已经能开机进入 SpringBoard（约 4–5 分钟）。

- **能用**：显示 / GPU（Metal，走 Vulkan）、触摸、灵动岛、扬声器和麦克风、蓝牙（可连接耳机）、Wi-Fi 和蜂窝数据（LTE）、电话能拨通
  （VoLTE，上行正常）、USB（loader 的 adb fallback，HakiOS 里没有 adb）、`/private/var` 跨重启持久化。
- **还没解决 / 不能用**：
  - **通话下行没有声音**（上行正常，对方能听到你）。
  - **充电只有 ~2 W** —— HakiOS 没有 SOCCP pmic-glink 电池管理驱动，充电上限停在固件默认值。
  - UI 卡（Metal shader 编译）。
  - 第三方 IPA 的 seeding 在「Install IPA」里看不到。
  - 「存储」显示 0（挂的是 ramfs，只是显示问题）。

## 文档

- [STATUS.md](docs/pandora/STATUS.md) —— 完整的工作笔记（中文），约 2200 行，按时间顺序，最新的在最后。
- [patches/xnu-uefi.patch](docs/pandora/patches/xnu-uefi.patch) —— loader / OpenDuet 的改动，基于
  <https://github.com/oosexgang/xnu-uefi> 的 `5dd464a`。包括 UFS（HCE 复位、link startup、UTMRL）、SM8850 USB
  （dwc3 M31 / eUSB2）、pandora 板级描述和 `mpidr`、`BOOT_LINE_LENGTH` 608、logfs、payload 大小上限 / base，
  以及内核 bring-up 二分用的 checkpoint 钩子。
- [patches/xnu-12377-hakios.patch](docs/pandora/patches/xnu-12377-hakios.patch) —— 内核改动，基于 HakiOS 内核树
  （`xnu-12377-hakios`，分支 `hakios`，commit `41a643f`）：`bsd/dev/board/*`（adreno、cell、cs35l43、mpss、nas、
  sm8850_dsp、sm8850_adsp_*）、`iokit/Kernel/*`（MiniIOSurface、MiniIOMobileFramebuffer、BoardGPU）、
  `osfmk/arm/arm_init.c`。

## 这个分支里有什么

- `arch/arm64/boot/dts/pandora/{board.dts,soc.dtsi}` —— pandora 的板级描述
- `uefi/build-pandora.sh`、`uefi/make_pandora_pkg.py`、`uefi/pandoraPkg/` —— 构建 / 打包脚本
- `userland/userland/src/mpsslogd.c` —— modem 日志 daemon
- `tools/ios-hyper/phone/` —— 手机侧的小工具

## Applying the patches

The ios-hyper tree here already contains this branch's changes. The two patches above are for the two repositories
that live outside it (the loader and the kernel):

```
git clone https://github.com/oosexgang/xnu-uefi
git -C xnu-uefi apply /path/to/xnu-uefi.patch

git clone <HakiOS kernel tree>; git -C <kernel> checkout 41a643f
git -C <kernel> apply /path/to/xnu-12377-hakios.patch
```

非官方、实验性的移植。只用于已解锁 bootloader 的小米 17 Pro，风险自担。

## English

*HakiOS (iOS 27 userland + HakiOS XNU kernel) on the Xiaomi 17 Pro (codename pandora, Snapdragon 8 Elite Gen 5 /
SM8850), alongside HyperOS. It boots with the official xnu-uefi 0.8.0 UEFI loader + OpenDuet from the phone's own UFS storage.*

Origin: ported from the upstream [ios-hyper](https://github.com/melvincarroz/ios-hyper) (its HakiOS port targets the
Xiaomi 17 Pro Max, *popsicle*); this repository is its `pandora` branch.

Current state (2026-12-20): boots to the SpringBoard in about 4-5 minutes. Working: display / GPU (Metal via Vulkan),
touch, Dynamic Island, speakers and microphone, Bluetooth (headsets connect), Wi-Fi and cellular data (LTE), calls connect with VoLTE and the uplink
works (the other side hears you), USB (loader adb fallback), persistent `/private/var`. Still open: call downlink
audio is silent; charging is limited to about 2 W because HakiOS has no SOCCP pmic-glink battery manager; UI is slow;
a seeded IPA does not show up in "Install IPA"; the storage size shows 0 (ramfs). See `STATUS.md` for details.
