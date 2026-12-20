# pandora (`pandora`)

| | |
| --- | --- |
| Device | Xiaomi 17 Pro (pandora) |
| SoC | SM8850; `soc.dtsi` is a copy of popsicle's (same SoC) |
| State | Device-package skeleton, made 2026-12-16 from popsicle's package. **Not booted**: no UEFI port, no phone files, no value checked against the phone yet. |

Nothing in the procedure writes to the phone's storage until the install step. It is started with
`fastboot boot` and runs from RAM; a reboot brings Android back. It needs an unlocked bootloader.

## State

Nothing has been seen on the phone yet. First boot comes after the phone's own device tree, firmware
and a UEFI port for it are in place (see below).

Order of work:

1. Pull the phone's files with `tools/ios-hyper/phone/pull-phone.sh` (this branch accepts `pandora`)
   and its live device tree (`/sys/firmware/fdt`); keep both on the computer.
2. `tools/boards.py compare pandora --dts phone.dts` and fill `board.dts` / `soc.dtsi` from it. The
   values listed below are from another port and are leads, not confirmed here.
3. Add the UEFI port: Mu-Silicium has **no pandora package** today (only popsiclePkg is in this
   repository). Port it from popsicle's, or use HakiOS' newer OpenCore/OpenDuet kit.
4. First boot by [Documentation/porting.md](../../../../Documentation/porting.md): display in
   software first, then one feature at a time.

## What is known of this phone

From the iOS 16.7.16 port of the same phone
([ShueiTsuki/data-a-live](https://github.com/ShueiTsuki/data-a-live), `device/DT_FINDINGS.md`),
to be checked against this phone's own tree before it is relied on:

- Main panel: `qcom,mdss_dsi_q200_42_02_0a_p20_prim_dsc_cmd`, 1220x2656, command mode, DSC, 30 bpp,
  24-120 Hz; DCS brightness 0x51, two bytes, msb-first, 7..0x3fff (normal mode max 0x1554).
- Main touch: Synaptics S3910 (TouchComm v1, `S3910VA0A0-15.20`), SPI at 0x01a80000, interrupt GPIO
  158, reset GPIO 66, analog enable GPIO 117, I/O supply RPMh `L4I_E0`. Same family as popsicle's
  `touch-s3910`.
- Rear display: `qcom,mdss_dsi_q200_42_06_0a_sec_dsc_cmd`, 572x904 LTPO, command mode; FocalTech touch
  at SPI 0x01988000, interrupt GPIO 201, reset GPIO 185.
- Keys: power and volume down on the PMK8850 PON (0x013), volume up on TLMM GPIO 101.
- Framebuffer / splash: 0xfc800000, 0x2b00000. DSI0 0x9ac0000, MDP 0x9800000.
- UFS controller 0x1d84000, apps SMMU stream 0x60.
- CPU: six performance + two prime cores; PAC (`paca`/`pacg`) present, so arm64e is available.

## What a boot needs besides this package

- A UEFI port for pandora (see step 3 above).
- Firmware pulled from the phone itself: never committed.
- Apple's iOS 27.0 (24A437) for the iPhone 11 (`iPhone12,1_27.0_24A437_Restore.ipsw`).

## Notes

The device package was started with `tools/boards.py new pandora --soc sm8850`, which copied
popsicle's `soc.dtsi`. Every value in the SoC file is still popsicle's until the phone's tree says
otherwise. Popsicle's board values were not copied: `features` is empty on purpose.
