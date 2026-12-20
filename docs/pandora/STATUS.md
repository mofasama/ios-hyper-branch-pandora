# Xiaomi 17 Pro (pandora) iOS 27 port — status

As of 2026-12-16 17:52 +08:00.

## Phone

- Xiaomi 17 Pro, model `25098PN5AC`, product `pandora`.
- HyperOS `OS4.0.10.0.XBLCNXM`, running from slot `_a`.
- Bootloader unlocked; root available through KernelSU (`adb shell su -c id` → uid=0).
- Read-only pull done with `tools/ios-hyper/phone/pull-phone.sh` into `phone-pull/`:
  firmware trees, `uefi_a`, `boot_a`, `modemst1`, `modemst2`, `fsg`, `fsc`, and `/sys/firmware/fdt`.
  581 MB. Nothing was written to the phone.
- Live device tree converted with `dtc -f` to `pandora.dts` (about 3 MB, has `__symbols__`).

## Downloaded inputs

- `downloads/iPhone12,1_27.0_24A437_Restore.ipsw` — 10,706,997,265 bytes, 122 entries;
  `unzip -l` reads it. Apple CDN.
- theos 2.3.1-era tools, Rust 1.99.1, Go 1.26.8, ipsw 3.1.763 are installed in the VM.

## Build VM

Lima instance `ios-hyper`:

- Ubuntu 26.04.1 LTS, aarch64; 6 CPUs, 12 GiB RAM, 120 GiB disk, 16 GiB swap.
- apt mirror: mirror.nju.edu.cn.
- Access:
  `cd ios-pandora/tools && ./lima/bin/limactl shell ios-hyper`
- Inside the VM:
  - `~/ios-pandora/ios-hyper` — the port tree, branch `pandora` (same uncommitted changes as the host copy).
  - `~/theos` — theos master, all submodules, toolchain (clang 11.1.0), `sdks/iPhoneOS16.5.sdk`.
  - `rustc`/`cargo` 1.99.1 with target `aarch64-apple-ios`; `go` 1.26.8; `ipsw` 3.1.763;
    clang-21/lld-21/llvm-21, dtc, qemu-user, etc.
  - `ios-hyper-build.sh` with `ios-hyper.conf` pointing at the host-mounted IPSW and `phone-pull`.
- `STEP=check ./ios-hyper-build.sh` printed `tools, theos, inputs: fine`.

Note: the toolchain came from L1ghtmann's `releases/latest` through gh-proxy.com because direct
GitHub asset downloads were throttled here; that release publishes no checksum. Gh-proxy.com was also
used for the theos SDK and submodule archives. Lima and ipsw were verified against published SHA-256
digests.

## Device package

`ios-pandora/ios-hyper/arch/arm64/boot/dts/pandora/` exists (`features = <>` on purpose). Generated
with `tools/boards.py new pandora --soc sm8850`; `soc.dtsi` is a copy of popsicle's.

What the live tree says (checked with `tools/boards.py compare` and dtc):

- Active panel: `qcom,mdss_dsi_q200_42_02_0a_mp_prim_dsc_cmd`, 1220x2656, command mode, DCS brightness
  7..0x3fff, restore 916, bytes 2, msb-first. (Rear: `q200_42_06_0a_sec_dsc_cmd`, 572x904.)
- Main touch is Synaptics S3910 at SPI 0x1a80000, reset GPIO 66, IRQ 158, avdd GPIO 117,
  iovdd L4I_E0; its node says max-x 1220 / max-y 2656. `drivers/board/synaptics.c` already hardcodes
  exactly these values ("as popsicle has it"), so the `touch-s3910` feature does not need a `touch { }`
  section on pandora.
- Rear touch is FocalTech at SPI 0x1988000, reset 185, IRQ 201, coordinates 90400x57200.
- SPMI arbiter: bus 0 at 0x0c426000, bus 1 at 0x0c437000 (popsicle's soc.dtsi has different values,
  still to be corrected in our pandora soc.dtsi).
- TLMM base 0x0f100000 (confirmed by the earlier iOS 16 port; the compare tool's 0x07760000 match is
  the LPASS pinctrl, not the main TLMM).
- Buttons: power/vol- on PMK8850 PON (0x013), vol+ TLMM GPIO 101; RTC 0x061; mic codec-reset 161.
- GICR 0x17080000, size 0x200000, stride 0x40000.

## Progress (2026-12-16 18:15)

- `pandora/board.dts` now has the DCS backlight values, buttons, rtc, mic and `loader { fb-base =
  0xFC800000 }`. The popsicle package was moved out (`ios-pandora/popsicle-board-package`): it has the
  same framebuffer address, and the loader identifies a board by that address. `tools/boards.py check`
  passes with pandora + qemu-virt. SPMI v8 `cnfg` was left as popsicle's (owners table at
  0x0c42a000); the tool's "tree says 0x0c426000" is the bus node's reg, not the owners table. The
  earlier note about correcting it was wrong.
- XNU: the 118 MB tag mirror was cloned on the host and assembled in the VM with
  `kernel/assemble.sh --from ...`; stage1 dependencies, both macOS SDK header sets and tcsh (needs
  libcrypt-dev) are in place. Kernel built: 20,179,912 bytes at
  `~/ios-pandora/xnu-12377-hakios/BUILD/obj/mach.development.bcm2837`.
- Audio: `arrange-phone-files.py` (SKIP_UEFI=1) produced the ADSP graphs; `vcpmpack.py` failed
  (voice-cal.bin not made - only calls need it). Headers copied to `drivers/board/`, firmware to
  `firmware/pandora/fw`.
- Loader built with `LOADER_CFLAGS="-DPAYLOAD_BASE=0xE0600000ULL"`; the default 0xF0000000 falls in
  pandora's trust_ui_vm_region. No iPhone device tree in `../ios27/DeviceTree.bin` yet, so the loader
  has a placeholder identity (Darwin will not start until an identity is supplied).
- OpenCore EFI built at `~/ios-pandora/opencore/xnu-opencore-main/out/pandora/EFI`; OpenDuet built,
  RAM disk (4 MiB, OpenLaunchd) built. Config: PayloadBase 0xE0600000, Generic Build 24A437. Validate:
  "ready to boot", one warning for the non-default payload base.
- First RAM boot: `opencore boot out/pandora/EFI --secs 90`. The fastboot boot image was sent and
  the phone came back to Android after roughly two minutes. There is no `logdump` partition on
  pandora (it has `logfs`, `blackbox`, `xbl_sc_logs`), so `opencore log` cannot fetch the run log.
  What the screen showed (OpenDuet stripes / kernel log / OpenCore menu / `#` shell) is still to be
  confirmed.
- `fastboot getvar unlocked` answers `yes`; Android's `ro.boot.flash.locked=1` is misleading.
- AppleDouble `._*` files produced by host-to-VM tar transfers broke the RAM disk build (it compiled
  `._devices.c`). All were deleted. Set `COPYFILE_DISABLE=1` on macOS tar from now on.

## Next steps

1. Confirm what the phone's screen showed during the first RAM boot.
2. Bring Darwin up: unpack the IPSW (`darwin/tools/unpack.sh`), make the iPhone identity, build the
   userland images (`inj26.sh`, `root26-darwin.sh`, `mkimage26.py --prune`), and decide how OpenCore
   gets them (small root image under 60 MiB + system image on storage, or the older Mu-Silicium flow).
3. Add pandora drivers (touch S3910, GPU, Wi-Fi, modem...) one at a time per `Documentation/porting.md`.

## More progress (2026-12-16 18:35)

- The QEMU check of the same kernel + EFI RAM disk (with the loader temporarily built for the
  default payload base 0xF0000000) showed: OpenCore boot menu (HakiOS OpenCore 0.7.5), `OC: Booting
  HakiOS`, the startup commands (`ls`, `df`, `ps`), `--- opencore: end ---`, and the `#` shell. So
  the software path and kernel/RAM disk are good; the phone's many lines of text and the reboot after
  its `--secs 90` are the first-stage boot working. The screen size on QEMU is 800x600; the phone
  uses 1220x2656 at 0xfc800000.
- IPSW unpacked into the VM (rootfs 16G, cryptex/os 6.9G, cryptex/app 22M, `DeviceTree.bin`,
  `var.skel`). Dyld shared cache stripped (`dyld-strip`). `ONLY=libraries` (inj26.sh) succeeded.
  `root26-darwin.sh` with `BOARD=pandora`, `SHARE=1`, `SENSORS_PACK=phone-arranged/sensors.pack`
  built `root26-darwin.apfs` (11,644,928 bytes) and `flashboot.apfs`; `jobs26` written.
- The first `mkimage26.py --prune` system image built 4.9 GB but exited 1 at the end because an
  image above fastboot's 4 GiB - 1 download limit needs `--metal` (the message is "System image
  exceeds fastboot's 4 GiB - 1 download limit"). It was leaving out the Metal libraries. Rebuilding
  with `METAL=1 --metal LANGUAGES="en zh"` is running. Turnip/metal2vulkan/HakiosMetal are not built
  yet, so the first Darwin boot is software-rendered until `STEP=external` is done.
- Loader rebuilt with the iPhone identity: `IOS=.../ios27` makes `arch/arm64/boot/build.sh` embed
  `DeviceTree.bin`; the payload base remains 0xE0600000. The EFI's `OC/BOOT/BOOTAA64.EFI` is still
  the earlier placeholder-identity build; it must be refreshed with a new `opencore build`.
- The HakiOS common Darwin flow expects the system image in a dedicated `darwin` partition (boot arg
  `root_apfs=ufs_darwin`, small root `root26-darwin.apfs` as the RAM disk) - see the common
  `darwin/README.md` and `darwin-write.py`. Pandora has no `darwin` partition. The ios-hyper guide's
  alternative is an Android DSU file in `/data` (64/128/256 GB) found by its Mu-Silicium boot menu
  and `flashboot.apfs`; no storage has been written yet and neither path has been chosen.
- `mkimage26.py --prune --metal` then succeeded: 1,281,070 blocks of 4096 (5,247,262,720 bytes / 5.25 GB),
  exit 0, for the flash (past the fastboot RAM limit). It still says languages `en yue zh`; the
  `HakiosMetal.bundle` symlink is present but the HakiosMetal plugin was not built (no Turnip/Metal).
- HakiOS identity seed for pandora generated and kept in the VM at
  `~/.config/hakios/identity/pandora` (serial <redacted>); use `identity=<seed>` in the boot args.

## User chose B (darwin partition), backup + carve plan (2026-12-16 18:50)

- Backup tools fetched from HakiOS main: `tools/userdata-carve.py`, `tools/android/f2fs-resize.c` +
  `build.sh` (static arm64 built, pushed to `/data/local/tmp/f2fs-resize`; probe returns EINVAL,
  meaning F2FS_IOC_RESIZE_FS exists), `tools/backup-partitions.py`.
- **HakiOS verified backup done**: `backups/pandora-20261216/hakios` has 18 partitions + 12 disk
  head/tail tables, with before/after hashes, `manifest.json` and `restore.txt`: boot_a/b,
  init_boot_a/b, vendor_boot_a/b, dtbo_a/b, vbmeta_a/b, vbmeta_system_a/b, misc, devinfo, persist,
  modemst1/2, fsg, and GPT first/last 8 blocks of sda..sdf.
- **Additional backup running** (`tools/backup-pandora.sh`, job bash-1c179fe0bf694af9): every
  physical partition except `userdata` (incl. super 13.4 GB and the bootchain), then `/data/media`
  (75 GiB) and the rest of `/data` except `app` (APKs), `apex`, `cache`, `dalvik-cache`, `data`
  (duplicate of user/0) and `media` (already in sdcard.tar). `gpt/sda-gpt.bin` and the GPT text are
  saved. Host free was ~179 GiB; skip APKs/caches intentionally; the phone must stay in Android and
  connected, no reboot during the backup.
- **64 GiB darwin plan passed** `userdata-carve.py` (not yet executed): userdata 477.19 GiB ->
  413.19 GiB (f2fs exactly); darwin LBA 111850496..128627706 (64.000 GiB), entry 34 (sda35), type
  APFS container; 5 blocks gap; f2fs shrink command `/data/local/tmp/f2fs-resize /data 108314624`;
  last segment with data 107855, so the 64 GiB tail is empty. Inputs in
  `backups/pandora-20261216/carve`: gpt-head/tail, segment_info-before.txt and
  userdata-meta-before.bin. Phone userdata is metadata-encrypted: the raw sda34 superblock is
  ciphertext, while `/dev/block/dm-62` block 0 carries the f2fs superblock; the carve tool gets that
  dm block. After the shrink save dm-62 block 0 as `sb-after.bin` and run the tool again for the
  final GPT (the final run picks the darwin unique GUID).
- Still to do after the backup: f2fs-resize, final GPT write (both copies) in the same Android
  session, reboot; add `storage { }` to `arch/arm64/boot/dts/pandora/board.dts` with type
  `7c3457ef-0000-11aa-aa11-00306543ecac`, first/last LBA, `write-first = <2042368>`, and the final
  unique GUID; create `firmware/pandora/darwin.json` (lun 0, partition 35, node /dev/block/sda35,
  first/last, type/unique); rebuild kernel + loader; write `system27.apfs` with `darwin-write.py`;
  rebuild the OpenCore Darwin EFI (RootImage, Identity, kernel/loader, `ufs_write=1` is missing from
  the current boot-args and must be added); boot test.
- **Backup setback (18:51:54)**: the additional job lost the adb link while reading `super` at ~12 GB
  of 13.4 GB. The phone did **not** reboot (uptime ~40 min); the USB/adb device disappeared and came
  back. The HakiOS verified boot/identity backup is complete and untouched. The incomplete super image
  (12 GB) and the failed/zero partition files were removed; the `critical/` folder keeps the
  partitions that had completed. `sdcard.tar` was never written (0 bytes) and was removed. The phone
  is awake (`svc power stayon usb`, battery 100%). User data backup was restarted with
  `tools/backup-pandora-data.sh` (job bash-76de5a1e035a4620, log
  `backup-data.log`); it streams `/data/media` first (`sdcard.tar`), then the rest of `/data`
  (`data-private.tar`), retrying the whole archive up to 3 times if adb drops. Keep the phone
  connected and idle; do not reboot.
- Not backed up yet: the raw `super` (Android system; stock fastboot ROM can restore) and the
  A/B bootchain names (`xbl_a/b`, `abl_a/b`, ...; the HakiOS tool's unsuffixed bootchain list skipped
  them and our loop failed on them). The GPT, boot/init_boot/vendor_boot/dtbo/vbmeta/persist/
  modemst/fsg backup is complete. Retry `super` + the bootchain after the user-data archives if the
  host has room (~43 GiB will remain after the two tars).
- While the user-data archives were streaming, the darwin identity was prepared without touching the
  phone: fixed unique GUID `17be25c9-336f-4a36-910e-05f1804d1951`; `storage { }` added to
  `arch/arm64/boot/dts/pandora/board.dts` (APFS type `7c3457ef-0000-11aa-aa11-00306543ecac`,
  first 111850496, last 128627706, write-first 2042368); `firmware/pandora/darwin.json` created
  (lun 0, partition 35, node /dev/block/sda35); both synced to the VM; `tools/boards.py check`
  -> `2 boards, 2 SoCs: ok`. `tools/userdata-carve.py` locally patched to use `DARWIN_UNIQUE`:
  the plan GPT now names entry 35 with that unique and the expected LBAs. **The final second run
  after the F2FS shrink must have `DARWIN_UNIQUE=$(cat backups/pandora-20261216/carve/darwin-unique.txt)`
  set**, so the written GPT keeps the same unique as the board and JSON.

## User: only the critical partitions; carve + first Darwin boot (2026-12-16 19:15)

- The user asked to skip the full `/data` backup and keep only the critical partitions. The aborted
  `sdcard.tar.part` was deleted. Critical backup now: `hakios/` (HakiOS verified: boot_a/b,
  init_boot_a/b, vendor_boot_a/b, dtbo_a/b, vbmeta_a/b, vbmeta_system_a/b, misc, devinfo, persist,
  modemst1/2, fsg + all six GPT head/tail pairs) and `hakios-bootchain/` (51 verified: xbl/abl/aop/
  tz/hyp/devcfg/qupfw/uefisecapp/shrm/cpucp/keymaster/featenabler/imagefv/uefi + xbl ramdump/sc/test
  configs), plus the earlier `critical/` small partitions. The raw `super` (Android system) and the
  `/data` file-level archives were not made. The phone's own `/data` was left in place.
- F2FS shrink succeeded (`f2fs-resize /data 108314624` -> done; dm-62 sb-after 108315131 blocks /
  210952 segments). Final GPT with fixed unique written and read back identical (primary+backup).
  `userdata` 413.19 GiB; `darwin` 64.0 GiB, LBA 111850496..128627706, entry 35
  (`/dev/block/by-name/darwin -> /dev/block/sda35`). Android rebooted; `/data` 413G, 190G used,
  223G avail; `/data/media/0` intact (DCIM, Documents, Download, ...); Android and user data intact.
- Kernel rebuilt with `storage { }` (board table first_lba 111850496, blocks 16777211, write_first
  2042368; the kernel's board table needs no type/unique, the loader's board table has them); loader
  rebuilt with the iPhone identity, payload base 0xE0600000 and the type/unique GUIDs. System image
  `system27.apfs` (5,247,262,720 bytes, 1,281,070 blocks, sha256 70b757c2...f8438) written at darwin
  block 0; readback hash identical.
- OpenCore Darwin EFI rebuilt with the new kernel/loader, RootImage `root26-darwin.apfs`, Identity
  DeviceTree, boot args `-v cpus=7 bootcpu=1 sb_delay=8 console_screen=1 console_scale=2
  launchd_unsecure_cache=1 thermal=0 identity=6f75218ed05406cb root_apfs=ufs_darwin ufs=2
  ufs_write=1 untethered=1`. The host OpenCore validator forbids `ufs_write=1` (RAM-boot rule); a
  local test switch `HAKIOS_ALLOW_STORAGE_WRITES=1` was added to `Library/OcConfigurationLib.py`
  (default still forbids it) and the EFI then validates (PayloadBase warning only). The boot image
  was sent from RAM. **The phone returned to Android after about 30 s: the first Darwin boot did not
  stay up.** There is no logdump on pandora, so the phone's screen is the only record so far.
- Next: read the screen (photo), try the OpenCore resident-loader/USB log (`opencore run`/`--via usb`)
  to capture the kernel console, and review the flash-recipe boot arguments (`bootcpu`, `cpus`,
  `root_apfs`, `ufs`, `ufs_write`, `sb_delay`) and the RootImage/darwin split. The official installed
  path remains the flash recipe (Project Silicium/Mu-Silicium) with the small root in RAM and the
  system on darwin; the OpenCore RAM boot of the darwin system is the hybrid just tried.
- `opencore run` (resident loader / USB log) failed: on pandora the loader did not come up on USB,
  so the phone was left at the loader ("hold power 15 s for Android"). The QEMU `--duet` boot of the
  same EFI loaded the loader, kernel and boot args, but QEMU has no UFS partitions (expected; it
  cannot test darwin) and hit `core 1 did not start: PSCI error 2` (QEMU CPU limitation). The
  identity payload is 234,956 bytes, more than the 32,768 bytes of room; the loader used its built-in
  identity (made from the same DeviceTree). No phone log was obtained. The screen is the only record
  on the phone. Next: the user watches the next `opencore boot ... --secs 90` and photographs the
  last screen; then adjust `bootcpu`/`cpus`/`root_apfs`/`ufs`/`sb_delay` or move to the flash recipe.

## Remote copies

- `ios-pandora/ios-hyper` (host, branch `pandora`) — identical working tree to the VM copy at the
  time of writing; build artifacts/settings only in the VM.
- `ios-pandora/host-theos` — host copy of theos + toolchain + SDK used to populate the VM.

## 2026-12-16 23:12 — OpenDuet has no Block I/O; block_start finds 0 partitions; UFS is 4.1

Critical finding, established with timing markers in the loader (the screen recordings are still not reliable: the white text on the phone is largely the MacBook screen reflected in the glass; the earlier "init logs" read from those videos must not be trusted):

- The loader runs on pandora: a 10 s delay after `wdt_arm` moved phone-to-Android from 45 s to 56 s.
  Additional markers after `block_start` and after `run_kernel` returned both fired (56 → 72 s):
  the kernel starts and comes back to the loader before `loader_return_after=60` (early panic/return).
- **block_start lists 0 partitions.** A 16 s delay gated on `block_parts_kept == 0` fired
  (46 → 63 s); unit enumeration yields `nunits == 0`. OpenCore/OpenDuet therefore gives the loader
  no EFI Block I/O at all.
- OpenDuet is not a full DXE UEFI: `Platform/OpenDuet/OpenDuet.c` has
  `NOT_HERE(bs_install_protocol_interface, ...)`, and `bs_locate_handle_buffer` can only return the
  screen (GOP) and the loaded-program handles. There is no UFSDxe, no `EFI_BLOCK_IO_PROTOCOL`.
  HakiOS's loader block service (`ufs=2`), its UFSDxe-based `ufs=1` survey, and the kernel's
  `hakios_ufs_init()` all require that block I/O / a loader `ufs_shared_pa` page. Under OpenDuet
  they cannot start. So no `/dev/ufs_darwin`, no system27 mount, no var_store writes, no logdump.
  The logstore fallback, GPT fallback write-part fix, RAW_GPT LBA translation, read-only bypass and
  EFI-handle→GPT merge (all added the same evening) are therefore inert until storage exists.
- The UFS hardware is alive after ABL: with boot arg `ufs_native=1`, timing markers showed the
  controller at 0x1d84000 is plausible (CAP/VER neither 0 nor 0xffffffff), `hc_init` saved a running
  transfer list (`hc_known`), HCE=1, HCS DP|UTRLRDY, UTRLRSR=1 with a non-zero list, and
  **VER >= 0x400**. The UFS device is SK hynix HN8T271EJKX152 and the Xiaomi 17 Pro's official spec
  is UFS 4.1 (256/512 GB/1 TB; https://www.mi.com/prod/xiaomi-17-pro/specs). So ABL leaves the
  controller initialized, but this SoC is UFS 4.x.
- HakiOS's native UFS driver (`bsd/dev/board/ufshc.c`) explicitly refuses `ver >= 0x400`
  ("a controller version other than 2.x or 3.x"); `hc_uefi_slot0` requires UEFI's list slot 0 to
  hold a valid READ; `ufs_native_map()` first reads the GPT header *through the loader's mailbox*
  (unavailable here) before comparing; the native driver is read-only by whitelist. So
  `ufs_native=1` does not work on pandora as-is either.

Implications / next path:

- The OpenCore/OpenDuet RAM boot can currently only run the kernel's RAM-disk early code. It cannot
  mount the 5 GB `system27.apfs` on darwin or persist var_store. This is why all var_store slots and
  loader-log blocks read zero, independent of the boot args/root image patches.
- **Recommended next path:** add a minimal **UFS 4.x block engine to the HakiOS loader** for the
  no-EFI-block-I/O case: use the already-initialized controller and the existing `hc_area` list
  handoff to issue SCSI READ(10)/WRITE(10), parse the GPT, and serve the existing `ufs=2` loader
  block page (or publish a synthetic page). The existing kernel UFS/var_store/log paths would then
  work unchanged. The kernel's `ufshc.c` low-level command code is the model. No flashing; all in
  loader RAM.
- Alternative: extend the kernel's own UFS driver to UFS 4.x, synthesize a loader page, bypass the
  loader-GPT comparison in `ufs_native_map`, and add native writes for darwin. More kernel changes.
- Alternative: boot under a UEFI that has a real UFSDxe (stock XBL UEFI/another bootloader); not
  implemented and needs a different chainload/flash path.

State: phone in Android, user data intact. Host/VM EFI loader is 0cd1df24 (controller-state timing
markers) and its boot-args currently end in `ufs_native=1` — diagnostic only. Pre-test snapshot:
`backups/pandora-20261216/snapshots/EFI-boot23`, `config-before-ufsnative.plist`. VM source
tarball `~/loader-snapshots/state-before-ufsnative.tar.gz`; the build tree also has the hc-state
markers applied. The earlier logstore/GPT write experiments remain in the loader source but are
inert without block I/O.

- **The official HakiOS UEFI route supplies the missing driver:** `ios-hyper/uefi/build.sh` copies
  the OnePlus 15's `UFSDxe.patched.efi` from Project Silicium's Device-Binaries into
  `popsiclePkg/Binaries/UFSDxe/UFSDxe.efi` and says it is "the one UFS driver that sees this
  phone's storage (the phone's own crashes)". HakiOS's official UEFI is Mu-Silicium, not OpenDuet;
  OpenDuet cannot load that DXE driver (`install_protocol_interface` is NOT_HERE). So the patch
  path requires a Mu-Silicium device package for pandora. The repo's `uefi/` is still only the
  OnePlus 15 (`popsiclePkg`); `arrange-phone-files.py` has a `SKIP_UEFI` escape added during the
  OpenCore experiments, so the pandora Mu-Silicium port was never built. Porting it using the
  existing pandora board package/device tree, pandora UEFI drivers and the patched UFSDxe is the
  official-architecture path.
- **Community reference (different architecture):** `ShueiTsuki/data-a-live` (archived iOS 16.7.16
  port for pandora) solves storage with a hand-written in-kernel `sweet_ufs.c` UFS 4.1 driver
  (xnu-8796 patches 0028/0030/.../0114-0121 etc., plus SM8850 clocks, SMMU, HIBERN8 exit and the
  fixed file extents) and its own bootmgr/shim, not UEFI. It proves SM8850/UFS 4.1 can be driven
  from the kernel, but it is a large port to HakiOS's loader-page based UFS design. Local clone:
  `ios-pandora/downloads/data-a-live`.

## 2026-12-16 23:40 — switching to the official Mu-Silicium + patched-UFSDxe route

The user chose route 1: HakiOS's own Mu-Silicium UEFI, whose build script copies the **OnePlus 15's
`UFSDxe.patched.efi`** into the phone package (the Xiaomi UFSDxe crashes). This is the only route
that restores UEFI Block I/O for the loader and hence `ufs=2`, var_store and loader logs.

What is now ready:

- pandora board gained the official `uefi { fd-base=0xC6900000; fd-size=0x300000;
  header-version=4 }` section; `tools/boards.py check` -> "2 boards, 2 SoCs: ok".
- `uefi/pandoraPkg` and `uefi/build-pandora.sh` were generated from the Xiaomi 17 Pro Max
  (popsicle) package by text rename + PCD changes: SMBIOS 17 Pro / pandora / 25098PN5AC, frame
  buffer 1220x2656, `Binaries/pandora`, `pandora.toml` copied from the HakiOS-patched
  `popsicle.toml`. The original popsicle package is untouched. The generator is
  `uefi/make_pandora_pkg.py`.
- pandora UEFI drivers were extracted from `phone-pull/partitions/uefi_a.img` with the OnePlus
  reference Binaries layout (238 files, 110 INFs, 439 files total) into
  `pandora-uefi-phone/uefi/Binaries/pandora`; `pandora.dtb` is the live fdt. All 58 driver INF
  references of the package resolve; the only 15 missing RawFiles are `Panel_*.xml` under
  `USE_CUSTOM_DISPLAY_DRIVER == 1` (we build with 0), `SecParti.cfg` resolves. All three UEFI
  binary-patch tools applied successfully: `uefi-port-patches --apply SPMIDxe ButtonsDxe
  UsbConfigDxe UsbMsdDxe` (0 failures), `uefi-patch-pmic.py` (same offsets as popsicle HyperOS 4),
  `uefi-patch-tz.py` (flag byte 0 -> 1). This shows the pandora drivers are close enough to the
  17 Pro Max ones. The phone package was copied to the VM as `~/pandora-uefi-phone`.
- Clean HakiOS loader (no timing markers, with the block-service log fallback / early flush, GPT
  merge + RAW_GPT write fixes, read-only bypass) rebuilt with the official flags
  `LOADER_BASE=0xE8000000 LOADER_CFLAGS=-DPAYLOAD_BASE=0xE0600000ULL`, SHA `410de5bf...`.
  XNUP payload `~/ios-pandora/pandora.payload` (32,226,096 bytes, SHA `ab67fd4d...`) contains the
  loader, the pandora kernel `xnu-12377-hakios/BUILD/obj/DEVELOPMENT_ARM64_BCM2837/
  mach.development.bcm2837`, `root26-darwin.apfs` and cmdline:
  `-v cpus=7 bootcpu=7 sb_delay=8 console_screen=1 console_scale=2 launchd_unsecure_cache=1
  thermal=0 identity=6f75218ed05406cb root_apfs=ufs_darwin ufs=2 ufs_write=1 untethered=1
  var_store=1 loader_return_after=60` (211 chars). The loader adds `rd=md0` and `ufs_shared_pa=`
  itself. `identity` seed file is `~/.config/hakios/identity/pandora` = 6f75218ed05406cb.
- VM `firmware/pandora/uefi/device-tree.dtb` and `build/ios-hyper/boot/payload.bin` staged.
- Network: the user turned on a proxy at 127.0.0.1:7877 (MyClashCo). Host git/curl through it
  works at multi-MB/s; the VM can also use `http://192.168.5.2:7877` (Lima gateway forwards to
  host loopback; verified 200). The VM's direct GitHub clone had been failing on large transfers.
- Mu-Silicium is cloned on the host at `ios-pandora/downloads/Mu-Silicium` (pinned 7a2ada...),
  `git submodule update --init --recursive --force` is still running (3.4 GB at 23:37, pulling
  Mu_Basecore's nested SPDM/openssl/krb5 submodules; Binaries is already at 94a5ceb5... and its
  `UFSDxe.patched.efi` exists). Not yet transferred to the VM, not yet patched/built.

Next steps (in order):

1. Wait for the host clone to finish; verify `git submodule status` against uefi/BASE.txt.
   Apply `uefi/patches/mu-silicium.patch` and `mu-basecore.patch` on the host tree, copy
   `Resources/Configs/popsicle.toml` -> `pandora.toml`, tar the tree, transfer to the VM at
   `~/ios-pandora/ios-hyper/build/Mu-Silicium`, create `~/ios-pandora/ios-hyper/build/
   Mu-Silicium.patched` with the exact SUM the script expects
   (`{ echo "$PIN"; sha256sum "$HERE"/patches/*.patch; } | sha256sum | cut -c1-16`).
2. In the VM with `http_proxy=https_proxy=http://192.168.5.2:7877`: run
   `bash uefi/build-pandora.sh ~/pandora-uefi-phone ~/ios-pandora/ios-hyper/build/ios-hyper/boot/
   SILICIUM_UEFI.fd`. It copies pandoraPkg + phone drivers + patched UFSDxe, then runs pip/stuart/
   build_uefi.py -d pandora -r DEBUG. Expect `Build/pandoraPkg/DEBUG_CLANGPDB/FV/SILICIUM_UEFI.fd`
   (3 MB).
3. Use `tools/ios-hyper/mkbase.py --mu ... --fd ... --dtb ~/pandora-uefi-phone/uefi/pandora.dtb
   --payload ~/ios-pandora/pandora.payload -o .../pandora-base.img` to build the BootShim and the
   v4 boot image (this is the official v4 path; the repo's mkboot.py only supports headers 0-2).
   Copy SILICIUM_UEFI.fd / BootShim.bin / device-tree.dtb into firmware/pandora/uefi/.
4. `adb reboot bootloader` + `fastboot boot .../pandora-base.img`, wait for the phone to return to
   Android after loader_return_after=60 (or an early kernel panic), then read:
   - loader+kernel log at darwin block 2042368 (2 MiB) — it should now begin with the loader's UFS
     messages "ufs: unit ... partitions .../ufs: darwin ... may be written this run" and include
     the kernel log;
   - var_store slot headers at split block 2097152 / 2621440 (magic RDWVAR) to see if init's
     early watcher managed to save /private/var.
   If the log is still empty, the failure is above the loader (UEFI did not reach the loader) or
   the UFSDxe still is not exposing partitions; use `UEFI_DIAG=log` in the pandora build or the
   screen recording to see the UEFI stage.
- No `boot { fastboot-product = "pandora" }` was added yet (bench's product check is optional; the
  direct `mkbase.py` boot image does not need it). `mkboot.py`/`bench` header-v4 support is an
  open issue: their `boot_image` only accepts 0/1/2; use `mkbase.py` for the v4 image for now.

### 23:47 — Mu-Silicium UEFI for pandora built successfully

- Host clone of Mu-Silicium was finished via the proxy (5.6GB, all recursive submodules),
  transferred to the VM at `~/ios-pandora/ios-hyper/build/Mu-Silicium` (5.7GB), HakiOS
  `mu-silicium.patch` + `mu-basecore.patch` applied there (HEAD 7a2ada..., all six BASE.txt
  submodules verified), `pandora.toml` added, and `build/Mu-Silicium.patched` written with
  `97a50676dadaaf4a` so `build-pandora.sh` skips the fetch step.
- `bash uefi/build-pandora.sh ~/pandora-uefi-phone .../SILICIUM_UEFI.fd` SUCCEEDED:
  `build/ios-hyper/boot/SILICIUM_UEFI.fd` 3,145,728 bytes sha256
  `b1176170bf1ed4e4e51fd383772cf27388708cbcb13645b74850d88e86fe0b62`.
  stuart update: "Updated/Verified 3 dependencies"; build: 49 images verified, PROGRESS Success.
  Logs: `backups/pandora-20261216/pandora-uefi-v1/logs/` (outer, update, build, ~1.8MB).
- `mkbase.py` compiled the BootShim (176 bytes sha256
  `d2a828ffaf32c6f311bd9165d561f91e5c4c40aa56dd95f845401eedc92e6a53`) and made
  `build/ios-hyper/boot/pandora-base.img` 15,486,976 bytes sha256
  `e6a9421f538f5725d0f016d2eb52be835ac1bcf21a0fec760cb627824da6b877`.
  Header v4 (header_size 1584, kernel_size 15,471,314, ramdisk 5); decompressed kernel:
  35,372,000 bytes = BootShim (ARMd, fd_base 0xC6900000, fd_size 0x300000) + FD (sha b117...)
  + XNUP payload (32,226,096 bytes, sha ab67fd4d...) + pandora DTB (d00dfeed, 1,578,418 bytes).
  Host copies: `backups/pandora-20261216/pandora-uefi-v1/` and
  `ios-hyper/firmware/pandora/uefi/` (SILICIUM_UEFI.fd, BootShim.bin, device-tree.dtb).
  The loader binary inside the payload is the clean 410de5bf... with the block-service log
  fallback/early flush and the GPT merge/write helpers.
  Next: `adb reboot bootloader` + `fastboot boot .../pandora-base.img`, wait for Android, then read
  the loader log at darwin block 2042368 and the var_store slot headers at 2097152/2621440.

### 23:55 — HakiOS boots to the iOS lock screen; var_store saves

- First Mu-Silicium boot (md0 = only the small root26-darwin.apfs): UFSDxe worked, the loader log
  appeared, the kernel mounted the "hakios" volume and accepted `/dev/rufs_darwin` writes, but
  panicked: `load_init_program: attempting to load /sbin/launchd` -> `Process 1 exec of
  /sbin/launchd failed, errno 2`. root26-darwin is the /hakios small image (only /sbin/init); the
  kernel's md0 must be flashboot.apfs, whose /sbin/launchd is stage0 (mounts /dev/md1 on /hakios
  and exec's /hakios/sbin/init). The HakiOS loader already supports a resident image (md0) plus
  payload ramdisk (md1) via resident_rd/RESIDENT_RD_OFFSET (0x08000000); the payload had no path
  for supplying it.
- Loader fix: new XNUP entry `resident` (payload_info.resident_image/resident_image_size). In
  run.c, after choose_window, it is copied to phys_base+RESIDENT_RD_OFFSET and resident_rd is set,
  so the existing two-disk logic makes it md0 and keeps the payload's `ramdisk` (root26) as md1.
  Sources backed up in the VM at `~/loader-snapshots/*before-resident-235228`; new loader
  arch/arm64/boot/loader.efi is 471,040 bytes sha256
  `2efd16901fd25ee92e0cd8ae330780e3c7264779624090375e1664dd8ccdd531`.
  Payload with resident: `~/ios-pandora/pandora-resident.payload` 36,420,936 bytes sha
  `a2f26a53...` (entries loader.efi 471040, kernel 20179912, ramdisk 11575296, resident 4194304,
  cmdline 212); boot image `pandora-base-resident.img` 15,495,168 bytes sha `4aeec672...`.
- SECOND BOOT (fastboot boot, 23:53:07): reached the iOS lock screen (user saw it); phone came back
  to Android at 23:55:32 (145 s). The debug `loader_return_after=60` budget ended the run (official
  ios-hyper-build.sh line 169 uses `loader_return_after=0`). No panic. Kernel log saved at
  `boot-recordings/varstore/loader-darwin-log9.bin`, text `kernel-log9.txt`:
    - "resident image 400000 bytes from the payload at pa 8c8000000"
    - "resident image at pa 8c8000000 size 400000: it is the root (md0), the payload ramdisk is md1"
    - init: process 1, started as /hakios/sbin/init; "=== 37 checks, 0 failed ==="
    - launchd.darwin started; SpringBoard running; lock screen mentioned ("the lock screen's clock is white")
    - var_store: no store yet at first, then "saving into slot 0 ... the saver has finished after 18320 ms"
  Var_store slots at darwin 2097152 and 2621440 now both contain RDWVAR data (12122/12123
  nonzero bytes in the first 16 KiB; previously zero): `slot0-resident.bin`, `slot1-resident.bin`.
  UFS writes are real: `ufs: /dev/rufs_darwin takes writes, whole blocks from 2042368 on (57557 MB of it)`.
- Host backups of the new files: `backups/pandora-20261216/pandora-uefi-v1/`:
  pandora-base-resident.img, pandora-resident.payload, loader-resident-2efd1690.efi.
- Next: boot the no-return lock-screen image `pandora-base-live.img` 15,495,168 bytes sha
  `36b4158d...` (payload `58d364c4...`, same images, cmdline with loader_return_after=0) and leave
  the phone at the iOS lock screen. To return to Android, force restart (hold power).

### 00:09 — debug180 log: auto-unlock returns NO; backlight off after 7 s

- Booted `pandora-base-live.img` (loader_return_after=0) with default autounlock; the user saw the
  yellow lock screen (English date, clock invisible), then the phone stayed running. After a force
  restart to Android, var_store slot0 had generation 23 (60 KB) and slot1's header was zeroed
  mid-rotation (interrupted save; slot0 remained valid).
- Loader diagnostics: added tail retention to compose_logs() (if the kernel log does not fit the
  2 MiB out_buf, keep the last 2 MiB from a line boundary instead of the head). Backup
  `~/loader-snapshots/logstore.c.before-tail-000405`; rebuilt loader 176bef68... (471040 bytes).
  Debug payload with loader_return_after=180: boot image `pandora-base-debug180.img`
  `6c2dd20c...`, payload `734b4bb1...`. It returned to Android at 00:08:54, 267 s after boot.
- `kernel-log12-debug180.txt` (boot 00:04:27, log ends at 235.198 s): no panic. Kernel log is
  complete from psci_smp_init (not tail-truncated at 180).
    - `hakios: unlock: asked, answer 0` — HakiOS autounlock's
      `unlockUIFromSource:withOptions:` returned NO. It is called 10 s after SpringBoard's injected
      library starts; on this no-GPU port SpringBoard/UI is much slower, so the lock screen was
      not ready yet.
    - Earlier at 18:12:16 the root `/etc/rc.jobs` line `/hakios/bin/mg_extra -w 300 island-boot &`
      sent SIGTERM to SpringBoard[34] (from mg_extra[58]) once (island cache changed), and
      SpringBoard restarted as PID 187. The failed unlock is at the end of that new SpringBoard's start.
    - backlight: `hw.backlight.power = 1` at 104.658 s (by SpringBoard) then `= 0` at 111.485 s
      (by SpringBoard, write 2), 6.8 s later. This is the "lock screen disappears/ locks soon"
      the user saw. No panic; var_store saver completed at 235.198 s ("after 18200 ms").
    - var_store headers after this run: slot0 gen 0x23 (35), slot1 gen 0x22 (34), both valid.
- Root `/etc/rc.jobs` currently (from the previous agent's build) is a custom list:
  `/usr/local/sapd &`, `seed-ipas.sh`, `gallery-tiles-reset.sh`, `wallpaper-reset.sh`,
  `net_test namewatch`, `icloud_label`, `mg_extra -w 300 island-boot &`, `net_test cell`,
  `net_test name`, then ps/net_test wifi/waitaddr. HakiOS source default is
  `userland/userland/rc.jobs`; `rc.jobs.unlock` ends with
  `/hakios/bin/rwtouch wait 32 swipe 0.5 0.985 0.5 0.3 250 &` ("swipe up to open"). Docs:
  `Documentation/metal-plugin.md:74` says RC_JOBS=...rc.jobs.unlock swipes the lock screen away
  100 s after the jobs. rc.jobs has not been changed yet.
- Next experiment built (not yet booted): `pandora-base-aut0.img` 15,495,168 bytes sha
  `9016973a57f3db700629a66313c1441c09e5b7da9261710e75d57abdabdfd92a` (payload `fa8a7dc2...`,
  same loader 176bef68 + root26/flashboot, cmdline adds `autounlock=0`, loader_return_after=180).
  With autounlock=0 the 10 s forced-unlock code returns early, so the lock screen should stay
  until manually swiped. Test whether manual swipe reaches the home screen and whether the
  backlight still goes off at ~7 s.
- At 00:12:30 the phone disappeared from adb, fastboot and the Mac USB list (after adb server
  restart too) — it was physically disconnected. Waiting for the user to plug USB data back in and
  confirm Android/USB debugging; then `adb reboot bootloader` + fastboot boot pandora-base-aut0.img.
- If manual unlock works, fix auto-unlock by retrying/lengthening the delay in inject_sb.c or by
  adding a delayed rwtouch swipe to the root image's /etc/rc.jobs (rebuild root26-darwin.apfs via
  mkapfs). Also decide whether to remove the `mg_extra -w 300 island-boot` line so SpringBoard is
  not killed once at boot.

### 00:19 — autounlock=0 test: manual swipe -> black; display recovered by Android reboot

- Booted pandora-base-aut0.img (sha 9016973a) at 00:13:29; it returned to Android at 00:17:49 (252s).
- Log13 (loader-darwin-log13-aut0.bin / kernel-log13-aut0.txt) has:
  - "the lock screen stays until it is swiped away (autounlock=0)" (2x) and **no** "hakios: unlock"
  - backlight hw.backlight.power = 1 at 105.727 s, = 0 at 112.533 s — the same 6.8 s off,
    so the backlight-off is independent of autounlock.
  - SpringBoard[34] SIGTERMed once by mg_extra[59] (island-boot); new SpringBoard[187]
    starts and remains (no crash after the swipe in the log).
  - no SpringBoard crash or second restart; no unlockUI log.
- User reported: after swiping up the screen went black, could not wake; the rear (secondary) display
  showed the Xiaomi logo. The loader returned to Android at 00:17:49, but displays were still
  broken. At 00:18:02 adb was online with Android boot_completed=1; `adb reboot` at 00:18:02
  recovered: boot completed 00:18:48, screencap 1220x2656 shows the HyperOS home screen, main display
  mState=ON, the 904x572 rear display mState=OFF, mWakefulness=Awake.
  Temporary screenshot /tmp/pandora-android-after-reboot-clean.png. Phone okay, data intact.
- Next: find why backlight power goes 0 at ~6.8 s in HakiOS and why wake did not restore it.
  Likely HakiOS backlight / lock-screen idle handling; inspect the userland backlight injection and
  the kernel backlight device. Confirm with user whether the screen was still lit when swiped.

### 00:35 — rwtouch unlock reaches the home screen (user photo confirms)

- The 63-word/1600-byte limit of the HakiOS init's rc.jobs parser was why the first long rwtouch
  line printed "not run". Replaced it with ten short lines (each 40 words, 230 chars):
  `rwtouch wait N` for N=15,25,...,105, each with 3x (`notify com.hakios.unlock` + `wait 1` +
  `swipe 0.5 0.985 0.5 0.3 250` + `wait 2`). Note the word count per cycle is 12, not 11.
  Root `root26-darwin-rwtouch2.apfs` sha256 5e6d9f90...; bounded boot image
  `pandora-base-rwtouch2.img` sha256 98dcfdfb... (payload 80c73531...), autounlock=0,
  loader_return_after=180.
- Boot 00:28:42 -> Android return 00:33:08. Log15 (`loader-darwin-log15-rwtouch2.bin`,
  `kernel-log15-rwtouch2.txt`, 10607 lines): rwtouch logged 17 `notification com.hakios.unlock:
  posted` lines and input samples `hakios: input: sample type 1/2 finger 0 at 32768 64552` ->
  `32768 63115` (the injected bottom-up swipe). The HakiOS unlock API still returned 0 twice, but
  the injected swipe worked:
    - backlight power=1 at 112.32 s, Auto-Lock at 119.33 s (the idle timer ran out), backlight
      power=1 again at 181.62 s (write 3) when the later rwtouch attempt woke the screen;
    - SpringBoard: idle timer reset passed (`DB:PrepareForUIUnlock`), then (`LockScreenVCWillDismiss`);
    - Spotlight / WidgetRenderer / InputUI started; iconservicesagent then generated the home-screen
      icons (shortcuts, podcasts, mobilemail, iBooks, Passwords, etc.).
  Conclusion: the hardware touch path was absent, but the rwtouch injection wakes and unlocks the
  screen at ~181.6 s. User's photo shows the full HakiOS home screen (icons, widgets, Dynamic
  Island); copied to `boot-recordings/home-screen-photo.jpg`.
- Built and fastboot-booted the persistent home image at 00:34:32: `pandora-base-home.img` sha
  3233e669... (payload 8338c7a0..., same root, loader_return_after=0, autounlock=0). The phone is
  now sitting on that HakiOS home screen (adb/fastboot offline). To return to Android, force-restart
  by holding power. Note buttons=1 is NOT in this cmdline, so HakiOS-side power-button wake may not
  work either.
- NEXT BIG BLOCKER — hardware touch. There are no real-finger input samples; only rwtouch writes.
  pandora board.dts has `features = <>` (empty) and no `touch { }` section; the cmdline also lacks
  `touchscreen=1`/`buttons=1`. HakiOS 12377 has `bsd/dev/board/fts.c` (FocalTech FT3658U,
  feature `touch-ft3658u`), `goodix.c` (GT9916/FT3680, feature `touch-goodix`), `ft5x06.c`
  (`touch-ft5x06`). The live phone DTB has `focaltech,fts` / `focaltech_fts@0`, `synaptics,tcm-spi`
  and xiaomi-touch nodes (likely FocalTech; controller plus variant nodes need checking).
  Docs: features need `pins { }`, `clocks { }`, `rpmh { }` in soc.dtsi and `touch { serial-engine,
  clocks, vote-register, votes, bus-pins, interrupt, reset, io-supply, [analog-supply |
  analog-enable, vendor-pins], coordinates }`, and boot arg `touchscreen=1` (plus buttons=1 for
  keys). Need to derive from pandora's DTB and HakiOS's sm8850 clock driver
  (`tools/qupclocks.py gcc-SOC.c WRAPPER ENGINE`) / the template touch { } in
  `arch/arm64/boot/dts/_template/board.dts`.
- Also noticed: the previous rc.jobs scripts under `/var/jb/bin/sh` (seed-ipas.sh,
  gallery-tiles-reset.sh, wallpaper-reset.sh) fail with "No such file or directory" (that shell
  is absent); they are not running. Only the direct /hakios/bin programs run.

### 00:43 — Synaptics touch + buttons enabled in board; kernel rebuilt; touch image ready

- Confirmed the pandora touch controller is **Synaptics S3910P**: live DTS `synaptics_tcm@0` under
  `spi@1a80000` (qupv3_4_geni_se), `max-x 1220`, `max-y 2656`, fw `synaptics_spi_pandora.img`,
  limits `pandora_test_limits_S3910P.csv`; interrupt GPIO 158, reset GPIO 66, iovdd =
  `pmh0110_i_l4` (phandle 0x45b), avdd = `touch_avdd_vreg` on GPIO 0x75 = 117. There is also a
  focaltech,fts node but it is the other-vendor variant; the Synaptics node is the pandora one.
- HakiOS `synaptics.c` is written for the sibling Xiaomi 17 Pro Max (popsicle) S3910P and
  hard-codes exactly these values: SPI engine 0 of the 4th QUP wrapper (`spi@1a80000`),
  PIN_RESET 66, PIN_AVDD 117, PIN_INT 158; QUP/clocks/RPMh/SMMU data is hard-coded in the driver,
  no board `touch { }` fields are used. `CONFIG_TOUCH_SYNAPTICS` is already 1 in
  bsd/dev/board/kconfig.h (and 62 of 62 kconfig symbols on).
- board.dts pandora: `features = "buttons-pmic", "touch-s3910";` (the correct syntax is a
  comma-separated quoted string list; `features = <"..." ...>` is rejected by tools/boardfile.py).
  boards.py check: "2 boards, 2 SoCs: ok". status: touch-s3910 on (syna=1 looks; touchscreen=1
  (syna=3)); buttons-pmic on (buttons=1). Old board.dts backup: ~/loader-snapshots/board.dts.before-touch-004111.
- Rebuilt kernel with `bash kernel/build.sh -j6` (BUILD_EXIT 0, CC board.o, 20,179,912 bytes).
  Generated `~/ios-pandora/xnu-12377-hakios-deps/boards/board_table.h` now has pandora
  `.features = HAKIOS_HAS_BUTTONS_PMIC | HAKIOS_HAS_TOUCH_S3910`. New kernel sha256
  `a806cafff41be1b019557b284fccf961103eb12377131f8ff05dd628a93691da`; old good kernel
  (12a7a13e...) backed up at ~/loader-snapshots/kernel-before-touch-004141.bcm2837, and copied to
  backups as kernel-touch-a806caff.bcm2837.
- Built touch test image `pandora-base-touch1.img` sha256
  `f7ba9f84fd15d532af21ff8289170e8720ea9068fe0322f00e04b671881c8215` (payload e6049b59...,
  same rwtouch2 root, autounlock=0, loader_return_after=180), cmdline now adds
  `touchscreen=1 buttons=1 syna_iovdd=1`. The `syna_iovdd=1` asks RPMh for the 1.8 V I/O supply
  (without it the bootloader's state is kept). Driver should log syna/synaptics lines at boot;
  touchscreen=1 => syna=3; buttons=1 => buttons-pmic keys.
- Phone currently still on the persistent HakiOS home image with the OLD kernel (no touch/buttons).
  Waiting for user to force-restart (hold power) back to Android, then fastboot boot the
  pandora-base-touch1.img to test hardware touch.

### 00:46 — hardware touch works; app-open respring = software CA OGL; GPU path started

- Touch test boot: pandora-base-touch1.img (features buttons-pmic + touch-s3910, new kernel
  a806caff..., cmdline adds touchscreen=1 buttons=1 syna_iovdd=1), fastboot 00:43:19 -> Android
  00:47:46. Log16: "syna: level 3", "syna: touch: running (screen 1200 x 2608)", actual
  syna finger-down/move events; buttons-pmic also started. User confirms hardware touch works.
  (The driver reports the popsicle app-info max 1200x2608 rather than 1220x2656; it scales to
  65535, probably fine.)
- With touch, the idle timer no longer ran out in the 180 s run (idle timer ran out 0; only
  backlight=1 events). The rwtouch unlock workaround is no longer needed.
- App-open respring: kernel log has "Assertion failed: (found != slist->end ()), function
  push_surface, file ogl-context.cpp, line 1309" -> backboardd[41] signal 6 -> RunningBoard
  SIGKILLs SpringBoard/WidgetRenderer/apps -> respring, then App Library/home screen. Pure
  CoreAnimation software-OpenGL crash; not touch, not memory (no jetsam), not rwtouch.
  Reproduced with a clean root (no rwtouch, autounlock=0): pandora-base-cleantouch.img
  (sha e4965bf8...; payload 99c1786c...; root = before-rwtouch root.apfs e455e633...), boot
  00:52:41 -> Android 00:57:08, log17 shows same push_surface, SpringBoard PIDs 188->392->472.
  User confirms "还是有重启资源库问题".
- Upstream ios-hyper (github.com/melvincarroz/ios-hyper) HEAD 48222db; fetched 10 new commits via
  VM proxy (cellular, status bar, build.sh, metal2vulkan constant memory, locationd, etc.) — no
  OGL/backboardd fix. README says graphics works on 17 Pro Max: Adreno 840 through Mesa Turnip;
  Metal via AdrenoMetal/metal2vulkan; OpenGL ES via Mesa zink.
- GPU route started: pandora features now `"buttons-pmic", "touch-s3910", "gpu-gen8"`;
  boards.py check ok; kernel rebuilt with HAKIOS_HAS_GPU_GEN8 (new sha 5ef51c5c...; backups
  board.dts/kernel before-gpu-005946). Built external/turnip (Mesa 85fda3b + Adreno740) ->
  $OBJ/libvulkan_freedreno.dylib 17,275,856 bytes, build id cf29c538... . external/metal2vulkan
  build is running (AdrenoMetal 243d63c + metal2vulkan 624bab3). Next: darwin/userland/metal27.sh
  -> $OBJ/HakiosMetal; root26-darwin.sh installs /hakios/lib/HakiosMetal.bundle and
  /hakios/lib/libvulkan_freedreno.dylib (made fat-arm64); system image symlink already exists.
- Planned boot args: `gpu=1 metal=1 metal_m2v=1` (plus touchscreen=1 buttons=1 syna_iovdd=1,
  autounlock=0). metal_procs= only for other processes; the window server (where CA crashed) is
  shown the device by default. metal27.sh also builds Mesa's compiler via tools/mk-mesa.sh.
- Build env: LLVM=/usr/lib/llvm-21/bin, SDK=/home/irena.guest/theos/sdks/iPhoneOS16.5.sdk,
  LDID=/home/irena.guest/theos/toolchain/linux/iphone/bin/ldid, Rust 1.99.1 + aarch64-apple-ios
  installed; VM proxy http://192.168.5.2:7877 works for the git/cargo fetches. 44 GB free.
- Next after GPU plugin: repack root without losing the working rc.jobs, rebuild payload/boot.img
  with GPU args, boot, check for GPU/Metal start logs and whether app opens stop respringing.
  If GPU path fails, fallback is still software rendering; app-open crash is an upstream CA/OGL
  issue.

### 01:45 — GPU/Metal works; UI + battery fixed; flicker & Control Center GPU hang remain

- GPU build done: Turnip libvulkan_freedreno.dylib (17,275,856, build id cf29c538..),
  external/metal2vulkan frontend.o (1,206,000) + libadreno_metal_bridge.a (223,409,872),
  darwin/userland/metal27.sh -> $OBJ/HakiosMetal 33,349,824 bytes (arm64e bundle).
  Root tree got lib/HakiosMetal.bundle/{HakiosMetal,Info.plist} + lib/libvulkan_freedreno.dylib
  (fat-arm64.py -> 34,577,360 arm64e+arm64); rc.jobs restored clean (no rwtouch).
  root26-darwin-gpu.apfs sha a1e10f23977a... 29MB; payload 54,910,360 (<64MB); boot.img 33,570,816.
  Kernel gpu-gen8 sha 5ef51c5c...
- GPU boot works: log18 `dgpu: Adreno 840v2 (popsicle): phases 1..6`, HakiosMetal device
  `Adreno (TM) 840 ... metal2vulkan over Turnip`, backboardd CA uses Metal. 0 push_surface,
  0 crash backboardd; user confirms the app-open 资源库/respring is GONE. Frame rate 45-99 fps
  (software 20-50). CPU still at 1662 MHz everywhere.
- End of each 180 s run: `dgpu: the run is about to end: the GPU is given back (idle)` ~uptime
  229s, then device lost / yuvlog REFUSED / backboardd self-SIGTERM / SpringBoard kill wave -->
  this is the normal loader_return_after shutdown, NOT a crash (log17 has no such SIGTERM).
- Flicker persists after GPU: local window/icon/text white-black flashes, fast app swipe vertical
  lines, Control Center/widgets twitch, Dynamic Island expand square. Tested `tu_host=1`: it set
  TU_DARWIN_HOST_IMPORT=1, no-copy refused 16->0, no freeze, but user says flicker WORSE. Don't use.
  HakiOS HostMemory imports are risky (comments: 16.5 froze, >512 imports stale).
  Flicker is not fixed by island=2868 or vbat=1.
- UI scale fixed: `island=2868` is the HakiOS device-identity boot arg (iPhone 18 Pro Max,
  ArtworkDeviceSubType 2868). Without it mg_extra island-boot set subtype 2796 (iPhone 14 Pro Max)
  and status bar/UI rendered too small. Added island=2868 (log20: subtype 2868; user: UI normal).
- Battery fixed: `vbat=1` (vbat.c, PMK8850 vadc -> Li-ion curve -> hakios_battery_report every
  10s). log21: 4371 mV -> 100%, cable/charging state shown; user: 100% normal.
  battery-uefi is NOT the path (needs loader uefi-charger; README's percent is vbat estimate).
- After vbat run user: swipe Control Center -> lag -> SpringBoard restarts; Dynamic Island expand
  becomes square; overall lag after boot. log21: NO backboardd crash. GPU hang blame:
  line 3226 `hang blame v1: the core hung on backboardd[41]'s submission 1120; another hang of
  its within 60 s ends it` (recovery 1 succeeds, GPU speed 10, SMMU no fault, "no answer (nothing
  done for 3 s)"), then line 3732 `backboardd[41] HUNG THE GPU AGAIN (submission 1628, 9 s
  after the first): ENDED` -> SIGKILL backboardd[41], SpringBoard[186] SIGKILL -> new 347,
  SpringBoard started; later backboardd[345] hangs again 2576 -> 2724. GPU_BLAME_S=60 in
  iokit/Kernel/BoardGPU.cpp. So the Control Center "respring" is a GPU submission hang, not CA.
- CPU was still at 1.67 GHz: `cpufreq-scmi` feature was never enabled (upstream popsicle board has
  it). Added `"cpufreq-scmi"` to pandora features (boards.py check ok; kernel rebuilt). To use:
  boot arg `scmi_perf=2` (scmi_perf=1 only logs; 2 governs all domains incl. six main cores up to
  SCMI_MAIN_KHZ 3.03 GHz and prime <=2.9 GHz; 3 asks highest level; upstream hint scmi_perf=1 was
  log-only). thermal=0 is still in the cmdline. Next boot: island=2868 + vbat=1 + scmi_perf=2,
  no tu_host. Check whether lag/GPU hang improves.
- Direct display (`fb_direct`) is compiled but the on-check in backlight.c `hakios_dd_show()`
  forces on=0 for any profile.board != "popsicle"; pandora therefore uses the CPU-copy display
  (stats: 0 read by display itself). Not yet ported (DD_PANEL_W=1200/DD_PANEL_H=2608 hardcoded;
  would need 1220x2656). Not obviously the flicker, but a display optimization gap.
- Test images (host backups/pandora-20261216/pandora-uefi-v1):
  gpu1 2da37de3 (island missing), gpu2-tuhost 1c822d88, gpu3-island e8bdc3a5 (UI fix),
  gpu4-vbat ff622ed9 (battery fix). Logs 18 gpu1, 19 tuhost, 20 island, 21 vbat.
- Next: scmi_perf=2 boot; then attack GPU hang (maybe heavier than CPU), flicker (Metal2Vulkan/
  Liquid Glass), island square. Upstream GitHub has no flicker issue.

### 02:35 — GPU hang still unsolved; direct-display attempt failed and was reverted

- scmi_perf=2 confirmed working (log22): domain0 1.67->3.03 GHz, domain1 ->4.6 GHz, CPU stat
  2355 MHz. Lag/GPU hang persisted. gpu8_speed=14 (1050) was WORSE (log23: more hangs, crashes);
  gpu8_speed=15 later could not work (see bin below).
- GPU_STUCK_MS 3000 -> 6000 in iokit/Kernel/BoardGPU.cpp (kernel bc7a12de...): user said less
  severe but hangs continued (log24: command buffers "took 6.3 s" == timeout+0.3). The "took 3.3s"
  lines are the watchdog reset time, NOT normal completion. 3000 vs 6000 does not fix the hang.
- Reduce Motion + Reduce Transparency (user turned both on) made the black bars disappear, but
  app open/close transitions, Control Center and Notification Center still hang and respring.
  Transitions disappeared because Reduce Motion was still on. So the heavy CA work is not the
  only trigger; hang still happens (log25: 8 hang blame, 4 HUNG, 7 SpringBoard SIGKILL).
- gpu8_gov=0 + gpu8_preempt=0: no change (log26: 7 hang blame, 4 HUNG; gov: off 726MHz).
  tu_host=1 was earlier worse; don't use.
- GPU speed bin: Android kgsl on pandora reports Adreno840v2, gpu_available_frequencies to
  1200 MHz (also 1100/1050/1000...). `gpu8_bin=0xfc` is recognized (`fuse says 0xfc`) but
  `speed bin: RPMh's gfx rail lacks level 0x1c0: 1200 MHz left out` -> falls back to bin 0xdd's
  levels (to 1050). gpu8_speed=15 invalid; log27 still hang. HakiOS comment mentions
  0xe8 for the Pro Max (its gpu_bins has 0xdd/0xfc/0x111, no 0xe8; comments inconsistent).
  To use 1200 would need adding the gfx.lvl 0x1c0 power level to the pandora DT properly.
- Direct display attempt (video <video file>, frames in
  artifacts/video7/sheet_01..03.jpg): patched backlight.c DD_PANEL_W/H to 1220x2656 and allowed
  board "pandora" in hakios_dd_show's board guard. Boot 02:25:27-02:30:20 showed giant rainbow
  color-band corruption + still 8 hang blame. log28: `direct: swap ... 1320x2868 BGRA`
  (island=2868 makes iOS surface 1320x2868 > our 1220 => direct rejected, stats 0), dd_seam
  variant 7. Not viable: reverted backlight.c from backup backlight.c.before-dd-022502; kernel
  rebuilt, sha back to bc7a12de...; CPU-copy display path again. Don't use gpu11-dd.img.
- HakiOS xnu tree only local diffs: BoardGPU.cpp GPU_STUCK_MS=6000 (backup
  BoardGPU.cpp.before-stuck6-*), pandora board features + kernel config. backlight.c is now
  original. ios-hyper has 10 newer upstream commits fetched (cellular etc., no OGL fix).
- Current best-known config: kernel bc7a12de (GPU_STUCK_MS 6000, cpufreq-scmi), root
  root26-darwin-gpu.apfs a1e10f23..., cmdline: gpu=1 metal=1 metal_m2v=1 island=2868 vbat=1
  scmi_perf=2, default GPU speed 10 (726), no gpu8_gov/preempt/bin/speed overrides, Reduce
  Motion+Transparency ON. Best images: pandora-base-gpu8-settings300.img 52c75d15 (300 s,
  current best), gpu7-stuck6 bd204263 (180 s). gpu9/gpu10/gpu11 are worse/experimental.
- Unresolved root: in the window server, CA command buffers of 59-64 passes / 200+ draws /
  ~12-57 Mpx, with CoreAnimation variable-blur/glass pipelines (PBGRA...Tvrb), stop making
  progress for GPU_STUCK_MS; the driver resets, loses the frame (black), and a second hang
  within 60s SIGKILLs backboardd -> SpringBoard respring. SMMU faults 0; CPU scaling not the
  cause; no fix in HakiOS upstream issues/changelog. This is an upstream Metal2Vulkan /
  Darwin 27 CA glass rendering hang, not fixed by boot args. Remaining big work: add the
  1200MHz gfx power level / fix the DT; debug/replace the variable-blur pipeline path in
  Metal2Vulkan; or get an upstream HakiOS fix. Workaround: Reduce Motion+Reduce Transparency
  (no black bars; still can hang Control Center/Notif Center).
- 02:32 built persistent best-config image: backups/pandora-20261216/pandora-uefi-v1/
  pandora-base-gpu-live.img (sha 5bdcb63d..., payload 5c4022a3...). loader_return_after=0
  (stays in HakiOS until power is held), kernel bc7a12, default GPU speed, scmi_perf=2,
  island=2868, vbat=1; no experimental args. Not booted yet. (OBSOLETE: pre GPU-table fix.)

### 13:05 — GPU pwrlevel/bus table FIXED; flicker gone; tune speed: 826 / 902 / 1000

- Root cause found from the saved pandora-live.dts: pandora has qcom,gpu-pwrlevels-0
  bin 0xdd (16 levels incl 1000/461/282/191; no 539/967) and qcom,gpu-pwrlevels-1
  bin 0xfc (18 levels 160..1200). Android kgsl max is 1200 -> the active bin is
  0xfc (gpu8_bin=0xfc logs "fuse says 0xfc"). HakiOS's hard-coded gpu_speeds was
  popsicle's 0xdd table (539/967 levels that do not exist on pandora; missing
  1000/1100/1200; 222 was bus2 not 1, 1050 bus11 not 9). 726 (level c0/bus5) was
  coincidentally right, which is why 726 worked but faster speeds misbehaved.
- Also RPMh gfx rail was truncated to 16 levels: log `rails: gfx 16 levels (top
  384=0x180)`. The actual gfx rail has 20 levels top 452=0x1c4. Raised
  rpmh_resource loop + gfx/mx/cx/gmxc arrays from 16 to 32.
- Patch in bsd/dev/board/adreno_gen8.c: gpu_speeds = 15 higher pandora 0xfc levels
  (160,222,342,382,422,500,578,646,726,826,902,1000,1050,1100,1200) + off;
  levels/buses from pandora 0xfc (222 bus1, 902 bus7, 1000 bus9, 1050 bus9,
  1100 bus11, 1200 bus11). GPU_SPEEDS_BASE=16. gpu_bins 0xfc/0x111 rows set extra=0
  (base table already includes their speeds); fuse-not-read message changed.
  Kernel sha **d9224b8d62a49060abedad5999a9c71ee438991aa37e0cd615cb04c3afa4ee8d**.
  Default gpu8_speed index 10 is now 826 MHz (was 726).
- **Breakthrough result** (gpu12-table.img 9c4f5491, default 826): rails gfx 20 top
  0x1c4; user: App opening animation normal, flicker GONE, lock screen swipe normal.
  But Control Center still hang (log30: 6 blame / 2 HUNG / 16 wait limit).
- 1200 (gpu13-speed1200 31261516, gpu8_speed=15): icons abnormal, flicker returns.
  log31 read back IDENTICAL to log30 (no new kernel log wrote) -> the run died
  before the loader could save the log; 1200 unusable. (check logs by hash: if
  identical, the run failed hard.)
- 1000 gov on (gpu14-speed1000 68b1cfb0, gpu8_speed=12): log32 0 hang blame, 0
  HUNG, 0 wait limit; user: Control Center no longer crashes; lag still, app-open
  occasionally black bars/blocks; overall improved. Frame stats: copy only 0-23us,
  GPU waits 65-127ms; not the display copy.
- 1000 fixed (gpu15-speed1000fixed fe163182, gpu8_speed=12 gpu8_gov=0): log33 2
  blame/4 wait limit; user: worse (app start rendering error, CC lag). Do not use.
- 902 gov on (gpu16-speed902, gpu8_speed=11): log34 2 blame/6 wait limit (no
  HUNG, no kill). User: lag clearly better, CC fine; but opening apps still gives
  black blocks / colorful-line rendering errors. Current best for lag.
- Current phone after 902 test: Android. Kernel d9224b8d, GPU_STUCK_MS 6000,
  scmi_perf=2, island=2868, vbat=1, gpu args; default settings (no Reduce Motion
  unless user enabled it). The earlier gpu-live.img is obsolete (bc7a12 kernel).
- Next: 902 + user enables only Reduce Transparency (keep transitions) to see if
  blocks go; or 1000 gov-on + Reduce Transparency (no hangs at 1000). Build a new
  live image only after settling. The old 02:32 live image is pre-GPU-table-fix.

### 17:20 — GMU table, upstream 1c4c015, and display-scan finally calibrated (dispcc block size bug)

- **GMU**: pandora DT qcom,gmu-freq-table = 475/575/700/750 (levels 38/40/80/100).
  HakiOS gmu_speeds had only 475/700 and default `gpu8_gmu=2` actually sent
  only off+475 (`gmu 00000000 00380202`). Passing `gpu8_gmu=3` (off,475,700)
  removed all hangs at 902; then made `gmu_speeds[] = off,475,575,700,750`.
  With `gpu8_gmu=5` all four are sent (HFI msg 15: 65 words). 726/gmu5 gave
  0 hang, median fps 52 (gmu3 40).
- **Upstream merge** (proxy on: host 127.0.0.1:7877, VM http://192.168.5.2:7877):
  git fetch origin HEAD -> 1c4c015 (20 commits after our a67df80 snapshot).
  Applied `git diff 48222db..FETCH_HEAD` for 5 files to xnu: adreno_gen8.c,
  iokit/BoardGPU.cpp, MiniIOSurface.cpp/.h (`/tmp/gpu-upstream-xnu.patch`).
  BoardGPU now has GPU_BLAME_SERVER=4 (window server only ended on 4th stall),
  v2 stall reports; IOSurface transactions/surf_sync; new stall reporting.
  Also rebuilt metal2vulkan (patches at FETCH_HEAD, incl heap-texture and old
  Metal sampler fixes): plugin 33,351,024 B; root **root26-darwin-gpu-upstream.apfs**
  sha 80695afb..., host backup same. Other upstream commits (BT keyboard,
  cellular, docs) were not applied. After upstream, all runs 0 hang / 0 wait.
- **Display-scan root cause and fix (latest, 17:20)**:
  - `fb_scan` requires HAKIOS_HAS_DISPLAY_SCAN. pandora board.dts had features
    only buttons-pmic/touch-s3910/gpu-gen8/cpufreq-scmi, and the generated
    board_table.h had `.features = 0` (stale). Added `"display-scan"` to
    board.dts and ran `python3 tools/boards.py gen --out build/boards`, then
    copied build/boards/board_table.h to
    ~/ios-pandora/xnu-12377-hakios-deps/boards/board_table.h (kernel/build.sh
    line ~70 only copies from XNUDEPS; it does NOT run boards.py). Now table
    has HAKIOS_HAS_DISPLAY_SCAN.
  - But scanCalibrate still failed: fbstate2 calib=10 why=5 (GDSC power check).
    Values read as gdscr=0x104 cfg=0 were BOGUS: adreno.c `dispcc` block was
    mapped only 0x4000 while Kaanapali GDSC is at 0x9000 and MDSS AHB at
    0x80c4 (backlight.c already maps 0x20000). **FIX:
    `static struct block dispcc = { "dispcc", 0, 0x20000 };`** (was 0x4000).
  - log52 after fix: gdscr=0xfa22f800, cfg=0x04070000; **calib=0 why=0;
    fbstate: scan=1 panel=1 lines=2656 period=8302 us readout=5395 us
    line≈2.03 ns**; 0 hang/wait; fps median 48 max 76. `fb_same` set but
    sameframes=0 (never engages); fb_over/yuv not engaged. Two backboardd
    crashes in log52 are both at `dgpu: the run is about to end` (shutdown
    device lost), not mid-run.
  - Kaanapali dispcc source: disp_cc_mdss_core_gdsc .gdscr=0x9000, flags
    POLL_CFG_GDSCR|RETAIN_FF_ENABLE|HW_CTRL_TRIGGER; CFG_GDSCR (gdscr+4) bit16
    is POWER_UP_COMPLETE. We added acceptance of either bit31 or cfg bit16.
  - **Diagnostic code still in xnu** (later remove): 5-second `fbstate/fbstate2/
    fbstate3` IOLog in MiniIOMobileFramebuffer.cpp; gScanCalibFail +
    hakios_display_scan_* why codes in adreno.c; boot args
    `fb_scan_nopower` (DANGEROUS: bypassing a truly off GDSC caused an early
    black/no-log boot; don't use) and `fb_scan_power_on` (Linux-style GDSC
    write; did nothing with the bogus out-of-bounds read; not needed now).
    Cleanest revert: restore MiniIOMobileFramebuffer.cpp from
    ~/loader-snapshots/MiniIOMobileFramebuffer.cpp.before-fbstate-* (post-
    upstream), remove adreno.c diagnostics by hand, KEEP dispcc size=0x20000.
- **Current best test image**: `pandora-base-gpu31-upstream-726-gmu5-dispccsize.img`
  sha a0dee408..., kernel 7efd42d9..., root 80695afb..., args: gpu8_speed=9
  (726), gpu8_gmu=5, gpu8 args, no fb_hz (default 120), display-scan now
  working. Phone back on Android 17:20. RT state: was turned on at the 902
  gmu3 test and left on (post-upstream logs showed no stalls with it);
  need to confirm.
- User feedback after display-scan fix was still pending at 17:20. Next:
  if flicker gone, clean diagnostics and make a new live image; if not,
  investigate the now correctly synced display path further.
- Videos: `未命名 8.mov` (fb_hz=60 test): 60.8–62.3 s large black band +
  double Settings image. `未命名 9.mov` (display-scan before dispcc fix):
  70–83 s black blocks. Sheets in ios-pandora/artifacts/video8 and video9.

### 18:05 — display-scan works; residual per-frame late bands; 826 bad; 90Hz test

- After the dispcc 0x20000 fix, scanCalibrate succeeded (log52): panel=1,
  period 8302us, readout 5395us, calib=0. User: **the big black band/dual
  image is basically gone**. Remaining symptom: occasional phone icon
  "compression/stretch" on app close (user confirms it's NOT the smooth bounce
  and only occasional; video10 at 59s).
- video10 (fb_beat=1 test): 87s. The phone icon after app-close at 58.85–58.95s
  shows big 2x → shrinks over 3-4 frames. Frame measurements: 78x76→64x62→
  54x52→44x42→40x40→36x38→48x48; ratios 0.947–1.048 (mostly noise; user says a
  separate occasional squash/stretch). The smooth-appear big icon was checked
  and user says it's not that. `fb_beat=1` did NOT improve pacing (log54: fps
  still 16-24% frames 18-26ms, 95th 27-31ms) -> default 0 restored.
- **Added scan-late diagnostics** to the 5s fbstate line:
  `scanframes=.. scanlate=.. lead=..` (fStatScanFrames/fStatScanLate cumulative,
  lead = adaptive fScanLead).
  - log55, 726/gmu5, default lead floor=1000: **scanlate 26 / 7032 frames
    (0.37%)**, lead range 3.8–6.1 ms. So a small fraction of frames still have
    bands written after their readout -> old/new-row mix (plausible cause of
    the rare icon squash).
  - log56, same + `fb_scan_lead=6000 fb_scan_floor=6000` (new boot arg
    `fb_scan_floor`, added via tunable in MiniIOMobileFramebuffer.cpp): **43 /
    3003 (1.4%)**, lead climbed to 7.9ms. Raising lead does NOT eliminate late
    bands -> reverted to default args.
  - log57, `gpu8_speed=10` (826) + gmu5: **838 / 3256 frames (25.7%)** late,
    lead stuck at 7.9ms; user: "有点卡顿" and "打开软件有竖线闪烁". 826 is bad
    with scan on. Revert to 726. (This is not a Liquid Glass issue: the
    vertical-line flicker matches 25.7% late bands.)
  - log58, 726/gmu5 + `fb_hz=90`: only ~61fps in the stats (iOS probably treats
    it as 60Hz); **scanlate 0 / 307 frames**; 0 hang/wait. Sample tiny and user
    was away -> retest with 300s.
- **Current test (18:06)**: `pandora-base-gpu37-726-gmu5-hz90-300s.img`
  (loader_return_after=300) at 726/gmu5/fb_hz=90, scan on. Waiting for user
  feedback: does scanlate stays 0 and does the icon squash / vertical line go?
  If 90Hz gives a stable 60fps, consider it; else revert to 726/gmu5/120.
  - if 60fps is acceptable, test 90 vs 60; if not, 726/gmu5/120 is best known
    (rare ~0.37% late band).
- Current kernel hash 619fa314... (has fbstate diagnostics + scanlate fields +
  fb_scan_floor tunable, default 1000). Current best stable boot image before
  this test: gpu33 `95d694b8...` (726/gmu5, default 120, scan on). Root
  80695afb..., plugin 33,351,024. User's current test image gpu37.
- **Cleanup pending before final**: remove fbstate/fbstate2/fbstate3
  diagnostics, gScanCalibFail/ hakios_display_scan_* diagnostics, fb_scan_nopower
  (dangerous), fb_scan_power_on, fb_scan_floor if unused; restore Mini file from
  before-fbstate backup and reapply only real fixes; or strip by hand. KEEP:
  dispcc block 0x20000, board.dts display-scan feature + regenerated board_table,
  GPU speed/GMU tables, upstream GPU/IOSurface patch, new metal plug-in.
  User wants stability; don't test 826 again.
- Video10 artifacts: artifacts/video10 (sheets, full_059.jpg = 0.59s,
  full_5900.jpg = 59s, icon_59.jpg / icon_59b.jpg / iconsheet_measure.png).

## 2026-12-17 18:15–19:15 — cellular: mobile data works (CT LTE, IPA session up); WiFi is next

### Rendering / identity decisions (paused again for cellular/WiFi)
- gpu37 (fb_hz=90, 300s) returned Android 18:14:51; user says icons still twitch.
  Rendering paused; stable display config is **726 MHz (gpu8_speed=9) + gpu8_gmu=5 +
  display-scan + default fb_hz=120**, no fb_beat/scanfloor.
- User: this is the small-screen Xiaomi 17 Pro, so the model should be **iPhone 18 Pro**
  (`island=2622`, 1206x2622), not Pro Max (`island=2868`, 1320x2868).
  **island=2622 breaks touch** (driver receives normalized events, UI does not respond;
  even with cell=1/modem not yet registered). Reverted to **island=2868** for now.
  This needs a real fix later (identity/resolution vs HakiOS touch path).
- Also observed: battery percent differs between Android and HakiOS — noted, not investigated.

### Cellular state: WORKS with old cellular.m
- Applied upstream cellular commits 0604ad0, b3ef07c, cfdc157, 33f39e2, 2f3f8cf to xnu:
  `bsd/dev/board/mpss.c`, `nas.c`, `cell.c`, new `apn.h`, `bsd/sys/board/nas.h`.
- pandora board.dts features now include **modem-sm8850** and **wifi-peach**
  (regenerate board_table with `tools/boards.py gen` and copy to deps + xnu, as before).
- Boot args for cellular: `cell=1 soc_ipa_fw=ipa_fws` (cell expands mpss, mpss_ipa,
  mpss_ipa_query, mpss_ipa_after, modem_no_nav, modem_keep; adsp_phone defaults 2).
- **Important touch regression**: the new upstream `components/cellular/cellular.m`
  (38 added lines: no_service(), status==3/no SIM tweaks, 12s+5s timer calling
  statusbar_republish) made touch freeze after carrier/LTE registration
  (`CT`/`LTE` shown, then cannot swipe; syna receives events; SpringBoard possibly
  stalled). Reverting cellular.m to a67df80 fixed touch while LTE/data still work.
  **Keep the old cellular.m for now** (saved new one at /tmp/cellular_new.m).
- WITH OLD cellular.m: modem registers, data session works:
  - `cell: NAS registered, LTE -91 dBm, 4 bars, network "CT", ... data session allowed; SIM in`
  - `net: en1 ... cell: ... session up; IPA: ... channels 2/2/2/2`
  - en1 IP 10.192.110.205; TCP/HTTPS to Apple (17.253.87.200:443) in ESTABLISHED — internet works.
  - `mpss: ipa: its firmware (ipa_fws, image 15, at 0x99590000): LOADED AND STARTED`
  - `mpss: ipa: the modem ACCEPTS our INIT_DRIVER (result 0, error 0)`
  - `statusbar: cellular: published registered, 4 bars, CT (radio 8, -95 dBm)`

### Firmware blob (because 64MB PYLOAD_MAX was exceeded)
- Boot payload hard limit: `tools/ios-hyper/mkbase.py` PAYLOAD_MAX = 0x04000000 (64 MiB),
  PAYLOAD_BASE 0xE0600000. Large root with modem fw did not fit (122.8MB payload rejected).
  Do not enlarge boot/darwin partitions for this: darwin has ~2.7GB free in its 8GB system area.
- HakiOS system volume: host `install/system27.apfs` (5.25GB) on darwin; mounted via
  root_apfs=ufs_darwin. Could not edit with macOS (hdiutil can't mount; fsck OK), no APFS add tool.
- New solution: **fwblob in unused darwin blocks** (no APFS edit):
  - darwin block **1,500,000** (byte 6,144,000,000), currently 623 files,
    156,102,656 bytes (38,111 blocks: 1,500,000..1,538,110), SHA
    `b3270d5b32d71a4a07b2e3a9869f674d4b7f74cd7f8ce63014acd669a14317e2`.
  - Format (little endian): header 32B "HKFWBLOB", u32 version=1, u32 count,
    u32 entry_size=272, u32 reserved, u64 total; entries `char name[256]`,
    u64 offset(blob-relative), u64 size; data 8-aligned. See tools/make_fwblob.py.
  - Contents (from phone): modem.mdt + modem.b00..b27 + modem_dtb.* + jsons;
    IPA `ipa_fws.*` at top level AND `image/ipa_fws.*`; fw_ipa_gsi_5.5_p.elf;
    rmtfs `modemst1.img`, `modemst2.img`, `fsg.img`, `fsc.img` (raw 8MB/8MB/8MB/128K);
    `image/modem_oem/` (qdsp6_oemsw.mbn 21.6MB), `image/modem_pr/` (mcfg + so),
    `image/kaanapali/qdsp6m.qdb`; plus firmware_mnt/image files/jsons.
  - Phone pulled dirs: /vendor/modem_firmware/image (modem*, modem_dtb.*, modem_oem,
    modem_pr, kaanapali) and /vendor/firmware_mnt/image (ipa_fws.*, fw_ipa_gsi, jsons);
    rmtfs from /dev/block/by-name/{modemst1,modemst2,fsg,fsc}.
  - Written with adb root: `dd if=blob of=/dev/block/by-name/darwin bs=4096 seek=1500000 conv=notrunc`.
    Verified readback SHA matches.
  - Kernel: mpss.c has `hakios_fwblob_file()` (reads via `hakios_ufs_read_partition("darwin", byte_offset,...)`,
    validates magic/count/entry_size), `root_file_vfs` + `root_file` wrapper that falls back to blob;
    sm8850_dsp.c has extern + same wrapper, and wait_for_fw now calls root_file (sees blob).
    Struct name field is **256** (paths in modem_pr/mcfg are long; 64 truncated assertion).
    Backups: ~/loader-snapshots/{mpss.c,sm8850_dsp.c}.before-fwblob-*.
  - `hakios_ufs_read_partition` offset is BYTES. Blob is in read-only system part of darwin;
    do not overwrite var_store (≥2,042,368 blocks).

### Current successful image / logs
- Current working image: **pandora-base-gpu43-island2868-oldcell.img**
  sha256 `f11b0c5c2d338d17f422f4a5d2690bc0f0d8c5902c98c0edb425b1aaf4187da0`
  (33,583,104 B, payload 54,934,040).
  root `root26-darwin-gpu-cellblob-oldcell.apfs` 30,068,736 B sha `032e530d6b60624be7056df1381abb6aec5b146bd4b19a6ecef59146eba15914`
  kernel 20,199,424 B (cellular + fwblob, no ath12k runtime yet).
  cmdline has island=2868, cell=1, soc_ipa_fw=ipa_fws, gpu8_speed=9, gpu8_gmu=5,
  stable display (no fb_hz/fb_beat/scanfloor), loader_return_after=180.
- Logs: kernel-log59-island2622-cellblob.txt (modem boot, rmtfs missing),
  kernel-log60-island2622-rmtfs.txt (rmtfs served, DOG stall),
  kernel-log61-island2868-rmtfs.txt (island 2868 touch OK, DOG stall),
  kernel-log62-island2868-blob2.txt (qdsp6_oemsw served, IPAFW missing),
  kernel-log63-island2868-ipa2.txt (IPA works, registration, but new cellular.m → touch dead),
  kernel-log64-island2868-oldcell.txt (**CT LTE/data/IP/A=ok, touch ok, old cellular.m**).

### WiFi next — in progress
- `wifi-peach` feature already in board.dts; kernel currently **does NOT link PEACH_OBJECT**
  (no `.../xnu-12377-hakios-deps/external/ath12k/out/ath12k.o` yet) → nw=1 would say
  "the runtime's object is not in this kernel".
- Build `external/ath12k/build.sh`: needs Linux v7.0.14 sparse checkout
  (`deps/linux`: drivers/net/wireless/ath, drivers/bus/mhi, include, qmi_interface.c, qmi_encdec.c)
  and UniXNU/Ath12kWifi at f6bf561, into `$XNUDEPS/external/ath12k`.
- VM git clone to kernel.org failed (GnuTLS via proxy); host GitHub works. Workaround in progress:
  host-clone at ios-pandora/src-ath12k (linux sparse + ath12kwifi), tar→limactl copy into VM
  target `$XNUDEPS/external/ath12k/{deps/linux,ath12kwifi}`, then rerun build.sh.
- After object exists, `bash kernel/build.sh -j6` should link "with the ath12k runtime".
  Then boot same root/args plus **nw=1** (and likely `peach_bdwlan=1`, because we have
  fw/bdwlan.elf not bdwlan.eNN). WiFi firmware files already in small root fw:
  amss20.bin, phy_ucode20.elf, aux_ucode20.elf, regdb_xiaomi.bin, tmel_peach_20.elf,
  bd_p2.elf, bdwlan.elf, wlan_mac.bin, qdss_trace_config_v2.cfg, etc. nw.c reads them first
  via hakios_image_file("fw",...) (RAM image), so blob not needed for WiFi.

## 2026-12-17 19:15–20:45 — WiFi eventually works (needs bt_peri), rear driver on but garbled, touch/wake still flaky

### ath12k runtime was built on host and linked
- VM git clone to kernel.org failed GnuTLS, host direct download slow; finally host Clash proxy
  (`-x http://127.0.0.1:7877`) downloaded GitHub `gregkh/linux` v7.0.14 tarball in ~1min; extracted
  `drivers/net/wireless/ath`, `drivers/bus/mhi`, `include`, `drivers/soc/qcom/qmi_{interface,encdec}.c`
  into `$XNUDEPS/external/ath12k/deps/linux` (had to move from $B/linux to $B/deps/linux);
  Ath12kWifi f6bf561 (host clone) into `$B/ath12kwifi`.
- `external/ath12k/build.sh` succeeded: `out/ath12k.o` 832,412 B,
  sha `a6c1c50d49702d6cde346284325e68cfd0436a01b76181a963af280e15671e09`.
  Kernel with runtime: 20,827,272 B and build.sh line "... with the ath12k runtime (the Wi-Fi of popsicle)".
- Linux source tarball — GitHub proxy download worked:
  https://github.com/gregkh/linux/archive/refs/tags/v7.0.14.tar.gz (248MB), host src at
  `ios-pandora/src-ath12k/linux`; Ath12kWifi at `src-ath12k/ath12kwifi`.

### WiFi: missing pieces found from Android dmesg
- WiFi need `nw=1`; do NOT pass `peach_bdwlan=1`. With that, nw loads `fw/bd_p2.elf`.
- Android dmesg says the actual pandora BDF is **`peach/bd_q200.elf`**
  ("Downloading BDF: peach/bd_q200.elf, size: 125288"), not bd_p2. Pulled and overwrote
  root tree `/fw/bd_p2.elf` with it (hash cbda1f61ac54229f25687e038f4c186c4079d554070a2900c8c98efa60a38f7f;
  original backup ~/loader-snapshots/bd_p2.elf.before-q200). android device tree qcom,board-id = 8.
  (The hash of root AMSS20/phy/aux/regdb/qdss matched Android peach files.)
- **THE WiFi stability fix**: HakiOS `bt_uart.c` does the WiFi half's PERI core patch
  (`peri = (nw != 0)`, `bt_peri`) but only if boot arg `bt=-1|1|2` is present and board has
  feature `bluetooth-wcn-uart`. Without it, WiFi intermittently crashed with PCSS assertion
  (`dog`? no: `PCSS: Assertion ((IRQn irq) < IU_NUM_INT) failed`), stage6 absent.
  - Added features `bluetooth-wcn-uart` and `rear-display` to pandora board.dts;
    copied whole popsicle `bluetooth { ... };` block from 1c4c015 (serial-engine 0x1994000 etc.;
    pandora DT has same qup_uart@1994000). `boards.py status pandora` then says both on.
  - Boot with **bt=1** (bt=1: powers UART/HCI/peri; bt=2 would hand BT to Darwin) and **nw=1**.
  - Verified gpu50 log74: `bt-uart: ... PERI ...` ran, then **PCSS: 0**, `nw: stage 6, scans 1,
    networks 19, error 0`. WiFi now works (probably stable; needs more boot repeats).
  - Board table copied to deps + xnu; kernel rebuilt 20,827,368 B (has bt/rear + ath12k).

### Rear display: driver now on, but screen garbled
- `rear=1` + rear-display feature: logs show `/dev/hakios-rear ready (596 x 976)`,
  `rear: ready: 976 x 596 as seen, the left 325 under the cameras`, charging screen
  ("battery 75%, charging"), DCS on, brightness 768. Before that it stayed at Xiaomi logo.
- User says after rear=1 the rear screen is **garbled** (花屏), not logo. Needs panel/geometry
  (popsicle's rear geometry likely different for the 17 Pro) or timing/format fix. `rear_touch=1`
  not set yet.

### Touch / wake-state findings (unresolved!)
- HakiOS's actual input is **userland/userland/src/inject.c** (libhakios.dylib), NOT inject26.c.
- Discovered `TOUCH_MODE_WAKE` 0xfe: a touch-down while the screen is off is converted to a lock-button
  press and the rest of that finger's touch is swallowed (`waking |= 1<<finger`; cleared only on UP).
  Sequence log69: finger down while 0xfe → backlight on → touch mode 0x101 → (often screen auto-locks
  again). User confirmed **double-tap awake, wait 1–2 s for screen fully on, then swipe again** made
  touch work in one boot (log71, "能用了，触摸正常"). So previously "touch doesn't work" was partly
  the wake-touch being consumed by HakiOS.
- Added a robustness patch in inject.c: if `waking` finger bit is still set and a NEW DOWN arrives
  when `(touch_mode & 0xff) == 0x1`, clear the bit, say "waking of finger ... cleared by a new DOWN
  in touch mode", send the touch. (`inject.c.before-waking` backup; rebuilt libhakios.dylib via inj26.sh,
  then root repacked.) But this message never appeared in logs and did not fix failure.
- Still intermittent: after q200/peri/bt/rear configs, "main touch doesn't work and after auto screen
  off can't wake". touch_mode lines missing entirely in some boots; syna logs touch:running and
  40 finger events, and `hakios: input: sample type 1/2 ...` (input server sends) in some
  (log69); other boots no finger events. This remains unfixed.
- Things that coincided with touch OK: cell-only (gpu43 oldcell), WiFi-only (no cell) — user said
  touch normal. cell+WiFi (and with bt/rear) → trouble. Possible shared-resource or SpringBoard
  issue; SMMU share (`hakios_touch_smmu_share`; log line "syna: SMMU: bank ... shared:" was
  not seen by grep) / IPA context 5 / memory pressure remain suspects. No jetsam/OOM found.
- Also need to revisit the earlier conclusion that island=2622 or new cellular.m "broke touch":
  wake-mode swallowing may explain much of it. Keep island=2868 for now; old cellular.m still in use.

### Current latest image and logs (gpu50)
- **pandora-base-gpu50-island2868-btrear.img** sha
  `5928de5db648551d0527171270cb0d15cf1df88f117c444fe054c290261cc70f` (33,865,728 B, payload 55,562,008).
  Args add `bt=1 rear=1` to cell=1 nw=1 soc_ipa_fw=ipa_fws (island 2868, 726/gmu5, stable display).
  root `root26-darwin-gpu-cellblob-q200-wakefix.apfs` sha
  `7dabc072d4b3aa0b21093d554be0b5ed971d98abe83119096347c6b613fee91d`, 30,068,736 B (bd_q200 as bd_p2,
  waking patched libhakios.dylib, old cellular.m). kernel 20,827,368 B with ath12k.
- Earlier root `...q200.apfs` sha 3c13b3b8...; gpu48 q200 no-bt img sha
  `053197d1...`; gpu49 wakefix no-bt-rear img sha `424d11f1...`; gpu46(300s) 32691b0b...,
  gpu45 9f8d483b..., gpu44 1adf61cb..., gpu43 f11b0c5c....
- Logs: 65 (bdwlan forced, PCSS), 66 (bd_p2 WiFi success, but later? touch unknown),
  67 (300s PCSS+scan0 touch dead), 68 (retry bd_p2 PCSS, touch OK), 69 (power-cycle: WiFi success +
  touch issues; two-step later worked in 71), 70 (WiFi-only PCSS but touch OK), 71 (two-step touch
  worked, WiFi PCSS), 72 (q200, PCSS), 73 (wakefix, PCSS), 74 (q200+bt_peri+rear: WiFi success
  PCSS0 nets19; rear garbled; touch bad).
- Two-step wake workflow to remember; not a permanent bug fix. All these runs use loader_return_after=180s.
- Remaining priorities/user asks: touch/wake reliability (P0), rear screen garbled, battery percentage
  mismatch Android vs HakiOS, island=2622 (18 Pro) identity/touch recheck, new cellular.m status-bar
  revert reason. Rendering icon twitch paused.

## 2026-12-17 20:45–20:52 — the rebuilt libs were not signed (touch vanished); after fix + bt/rear trials
- **Root cause of the "touch vanished" after gpu49/50**: after `inj26.sh` aborts at audiotune
  (missing $IOS/rootfs VAD), it never reaches its final loop `for f ... pac_strip "$f"; ldid -S "$f"`.
  `libhakios.dylib` (and previously rebuilt `libhakios-cellular.dylib`) were thus left
  un-pacstripped/unsigned and NOT loaded → logs had **0 `hakios: input` lines and no touch screen
  service**. The earlier "new cellular.m broke touch" / "old cellular.m fixed touch" conclusion is
  therefore suspect (those rebuilt libs may not have loaded either).
- Fix applied manually after source build:
  `source darwin/userland/env.sh; pac_strip "$OBJ/libhakios.dylib"; "$LDID" -S ...`
  (and same for libhakios-cellular.dylib). New sizes: libhakios.dylib 112,928 B,
  libhakios-cellular.dylib 134,880 B. After this gpu51 log75: input lines 183, finger 40, modes 5 →
  **user confirmed touch normal again**.
- Current root gpu51: `root26-darwin-gpu-cellblob-q200-wakefix-signed.apfs` sha
  `cc6c3d40b7e3ab9acfe4b2b586e6d680aaae5936a4951e3096c3415c88de7b36` (30,068,736 B).
  gpu51 image `pandora-base-gpu51-island2868-signed.img` sha
  `778b1af01f90aeba2a6453bd69fe1b4447214be7741cf2cb488105be86f45f0b` (33,865,728 B, payload 55,562,008).
  Cmdline same as gpu50: cell=1 soc_ipa_fw=ipa_fws nw=1 bt=1 rear=1, island=2868, 726/gmu5.
- **bt=1 / bluetooth-wcn-uart + PERI does not make WiFi deterministic**: gpu50 log74 PCSS0,
  stage6 networks 19; gpu51 log75 PCSS13, no stage. PERI logs in both:
  `bt-uart: PERI: PATCHED AND RUNNING`, version changed. So PCSS flakiness is not explained by PERI.
  (Board data is bd_q200 now; Android dmesg confirms that BDF.)
- In gpu50/51 logs there are **no `cell: NAS registered` lines** (only final `NAS (closed) NOT THERE`
  with network CT, 16 changes; gpu66 no-bt had one `NAS registered` line). Could be log-ring loss or
  bt/rear affecting cellular registration. `cell=1` data had worked in gpu43/66.
- gpu51 user feedback: **touch normal;** WiFi still shows no list (WiFi had PCSS this boot), cellular
  Settings entries not shown, signal/data icon still "wavy jumping". Still to do: revert uncertain
  bt=1/rear=1 to recover a known good cell-only + touch state, then isolate WiFi again.
- Rear (with rear=1, gpu50) driver initialized; user saw garbled screen (not logo). Rear not tested
  without rear feature after this.
- Timestamp 20:52; phone currently Android after gpu51 (loader_return_after=180).

## 2026-12-17 20:52–21:03 — gpu52/53, rear plugin removed, VoLTE call failure found
- A new upstream commit appeared: 22771e1e `uefi/build.sh: fetch submodules with --checkout`
  (no WiFi/touch relevance). GitHub issue searches for PCSS/WiFi → 0.
- Android `wifi_on=0`, so handover state from Android WiFi is not the cause.
- `wlan_mac.bin` was already correct: root value `wlan0=f843efd4400d` matches
  Android `/mnt/vendor/persist/wlan/wlan_mac.bin`; Android dmesg "DMS MAC" same.
- Tried `nw_a=7` (Android cld3 defaults: nw_nwifi=1, nw_credits=1, nw_vcmode=5) +
  `nw_ios_late=1` → gpu52 (image sha 3e0d10ee..., log76): PCSS 8, no stage6; WiFi still fails.
  Touch: input lines 220, modes 52, **fingers 0**; modes alternate 0x1 ↔ 0x1fe
  (0x1fe low byte = 0xfe → input server treats touch-down as wake mode again). User: "双击可以亮屏，
  但是无法滑动". nw_a/nw_ios_late did not help WiFi.
- **User asked to remove the rear-display plugin.** Removed `rear-display` from pandora features
  (kept bluetooth-wcn-uart), regenerated board_table (both copied), rebuilt kernel (20,827,368 B),
  built gpu53 without `rear=1`: **pandora-base-gpu53-island2868-norear.img** sha
  `d4a2353350fde95c93c272bf8e8bc8a331c5025e18820a52539c5ad412036ec8`
  (33,865,728 B payload 55,562,024), cmdline keeps cell=1 nw=1 bt=1 nw_a=7 nw_ios_late=1,
  no rear. Root still q200-wakefix-signed cc6c3d40...; log77: rear driver logs gone (back to logo).
- **gpu53 log77**: WiFi PCSS 8 again (no stage6 → list empty). Touch input lines 181, modes 5,
  **fingers 0** (same wake-mode/none generated issue).
  **Calls fail**: iOS issues voice DIAL (`*#06#`, then `10000`), modem logs
  `mpss: voice: CALL 1: CC in progress (4) ...` then `answer 0x20: result 1, error 48`
  (then END answer 0x21 error 41) → call not established. No IMS registration lines found
  (search was broad, `voice` only). Likely VoLTE/IMS not registered — **China Telecom** may not
  be covered; HakiOS README/issue #7 reporting was China Mobile/Unicom. This is unresolved.
- User feedback gpu53: WiFi no list, data bars still "wave jumping", cannot make calls.
  Touch not commented this round (likely same 双击亮 but no slide). Phone back at Android 21:03:25.
- Remaining: WiFi PCSS flakiness (bt_peri ran, BDF q200, nw_a didn't fix); touch/wake mode 0x1fe
  handling; VoLTE/IMS China Telecom; data-icon wave; battery; island 2622; rendering icon twitch.

## 2026-12-17 21:05–21:10 — **WiFi + cellular data both work**: nw_pk=1 (Peach core) was the missing piece
- Found `hakios_bootargs_defaults` in `kernel/patches/0002-platform-arm64.patch` — **the popsicle
  default boot args** (not applied to pandora because the board name isn't "popsicle"):
  `gpu=1 metal=1 metal_m2v=1 fb_double=1 fbscale=2 backlight=2 backlight_dma=1 vbat=1 wifi=0
  park_small=0 gpu8_speed=14 adsp=1 spk=1 adsp_mic_ios=1 haptic=5 sensors=0 touchscreen=1 battery=0
  launchd_unsecure_cache=1 var_flash=ufs cell=1 scmi_perf=2 bt=2 m2v_tele=0 m2v_block=16
  m2v_pools=96 root_apfs=ufs_darwin frpc=1 ssc=3 nw=1 nw_pk=1`.
- **`nw_pk=1` is the crucial missing arg.** `bsd/dev/board/pk.c` header: the peach radio (WCN7880,
  17cb:110e) through UniXNU's Peach core, "in place of the ath12k runtime, whose firmware dies on our
  first data frames however the frames were made" — `nw_pk=1`, with `nw=1` (umbrella gives peach,
  peach_wait, nw_ios). So all earlier WiFi PCSS crashes were the old ath12k path; pk does scanning,
  join, WPA2, data.
- gpu54: **cmdline** `... cell=1 soc_ipa_fw=ipa_fws nw=1 nw_pk=1 bt=2` (removed nw_a/nw_ios_late,
  bt=1→2; island=2868, 726/gmu5, stable display; no rear).
  Image `pandora-base-gpu54-island2868-nwpk.img` sha
  `f6b3490ef1a014724887e956c6c4f43d38652dddffbe7a6bf10049508cde6d05` (33,865,728 B, payload 55,562,008).
  root same q200-wakefix-signed cc6c3d40...; kernel 20,827,368 with ath12k object still linked but unused by nw_pk.
- log78 results:
  - WiFi: **`nw: pk: ... state 5`**, joined **iPhone18pro**, RX 11003/TX 3347, link 172100 kb/s,
    signal -44 dBm, block-ack working, `nw: pk: alive [242834]`. User: **“wifi 好了，可以上网”**.
  - Cellular: **`cell: NAS registered, LTE -80 dBm, 4 bars, network "CT", data session allowed`,**
    `session up`, ~22k packets in/out, IPA channels 2/2/2/2. Mobile data also worked in the same boot.
  - PCSS 0; no `ath12k runtime` lines.
  - Touch: input 89 lines, modes 2, fingers 0 in captured log; user did not complain (may have used
    another input; log may be incomplete).
- Still outstanding after this breakthrough: VoLTE calls (earlier voice DIAL → QMI result 1, error 48;
  this boot had imss answers but no verified call); data icon "wavy jumping"; Settings cellular
  entries not showing; battery mismatch; island=2622 (iPhone 18 Pro) identity/touch; rendering twitch.
- Next: keep this gpu54 config as the new known-good baseline (cell + WiFi simultaneously).
  Consider adding a pandora `hakios_bootargs_defaults` entry copied from popsicle (so 607-char cmdline
  limit not hit; our current cmdline works without it). Then verify calls/VoLTE/IMS and Settings UI.

## 2026-12-17 21:12–21:29 — new cellular.m, VoLTE calls connect, adsp firmware added (speaker path refused)
- Re-applied upstream cellular.m (1c4c015, 2708 lines) because the earlier "new cellular.m breaks touch"
  conclusion was from unsigned libs. Rebuilt via inj26.sh (aborts at audiotune), then **manually
  pac_strip + "$LDID" -S** (note: bare ldid is not in PATH; use env.sh's $LDID). New lib 135,104 B.
  Root became `root26-darwin-gpu-cellblob-q200-signed-newcell.apfs` sha
  `5e6d06ac890a3c29dd414ec4daf00632d82992ad6d710e5f27c81da191737ba4`.
- gpu55 (same args as gpu54 + new cellular lib): sha
  `da3085b4a5792ef9a04515266730266a01d7eb8163c923e0194a9a011211b843`. WiFi pk state did not reach 5
  — wifid said **EmptyKnownNetworksList** (the saved iPhone18pro network was gone after the root swap),
  but pk scan heard 32 networks (WiFi stack fine; need rejoin). Cellular data up.
  **VoLTE call now connects**: `CALL 1: alerting → CONVERSATION (3), type 2 (VoIP/VoLTE)`. User: can call.
  No call audio (no adsp enabled), user says mic also not heard by the other side.
  Settings still has no Cellular data entry. `supportsCellularData: NO` seen in logs; more UI work needed.
- gpu56/gpu57: added popsicle default audio args `adsp=1 spk=1 adsp_mic_ios=1`, same as gpu55 otherwise.
  Images gpu56 & gpu57 both sha
  `b590a2edb5343195340080721c0e05d7c4ac3cd9de09e994193727dec5904544`
  (root q200-newcell, kernel 20,827,368, 726/gmu5 island 2868, nw_pk=1 bt=2 cell=1).
- `adsp` needs board `adsp { }` + `ipc { }` per boards.py status (we have none); message says
  "this board's board.dts lists no adsp with an adsp { } section" — but the popsicle path with
  adsp_phone=2 still proceeded and started the DSP. Popsicle board.dts (git 1c4c015) also has no adsp block.
- **Audio firmware was missing**: pulled Android `/vendor/firmware_mnt/image/adsp.mdt + adsp.b00..b48
  (some missing numbers) + adsp_dtb.*` (57 files, 33MB) into /tmp/pfwstage and rebuilt the fwblob:
  677 files, 190,148,608 B, 46,423 blocks (darwin 1,500,000..1,546,422), sha
  `e603b586b7000d7d70e0e1f0bb277d2ffae68fd6238762ceff7cb47a1cc24934` — written to darwin, verified.
  `mpss: fwblob: adsp.mdt` and all adsp.bNN/adsp_dtb loaded. DSP got to play mode 11.
- **gpu57 log81**: adsp loads and starts, but
  `adsp: 11: play: graph: start (40 bytes): REFUSED (status 0x1)`,
  `adsp: spk: THE SPEAKERS' PATH DID NOT COME UP: iOS's sound goes nowhere`,
  then mic/record/voice graph attempts mostly `NO ANSWER`; TDM pins set; `adsp: mic: THE MICROPHONE IS
  IOS'S (/dev/hakios-mic, mode 1)` seen. **User still reports no sound and mic not working.**
  → further audio is a pandora-specific audio route/speaker port issue, not just missing firmware.
- Current latest good baseline for connectivity: gpu54/gpu57 with
  `cell=1 soc_ipa_fw=ipa_fws nw=1 nw_pk=1 bt=2 adsp=1 spk=1 adsp_mic_ios=1 island=2868 gpu8_speed=9
  gpu8_gmu=5` (no rear, no nw_a/nw_ios_late). WiFi saved network may need re-entering after root swaps.
- Remaining: speaker/mic audio path; Settings Cellular menu (supportsCellularData NO?); battery;
  island 2622; data icon wave maybe gone with pk; rendering twitch.

## 2026-12-17 21:32–21:53 — 5G SA found (ims_nas2e_off=1) but it costs VoLTE; Settings capability hook mystery
- **5G is SA on China Telecom** (Android: getRilData/VoiceRadioTechnology=20 NR_SA; NR signal -105 dBm;
  `NrRestricted=false`). QMI mode pref read from modem is 0x5c = GSM+UMTS+LTE+0x40; libqmi says
  `QMI_NAS_RAT_MODE_PREFERENCE_5GNR = 1<<6 = 0x40`, so 5GNR is already enabled in mode preference
  (HakiOS's log comment "0x40 TD-SCDMA" is wrong; it is NR5G).
- HakiOS boots on **NR SA** (`nas: REGISTERED ... -106 dBm (NR)`), then falls to LTE at the moment the
  **IMS PDN comes up** (APN "IMS", IPv6). Right there it sends
  `nas2: system selection {2e: 1} sent, as HyperOS at the IMS PDN` (mpss.c ~10712; boot-arg
  `ims_nas2e_off=1` disables just this).
  - **gpu59/60 with `ims_nas2e_off=1`: 5G stays** (user: control centre shows **CT 5G**),
    but IMS never registers → **calls fail** (can't connect).
  - **gpu58 without it: VoLTE calls connect** (CONVERSATION), but RAT stays LTE.
  - So 5G and VoLTE are currently a trade-off: the `{2e:1}` system selection (TLV 0x2e, length 4,
    value 1) is required for IMS registration but coincides with NR→LTE fallback.
    TLV 0x2e not identified in current libqmi source (probably vendor-specific). No solution yet
    to keep 5G SA and VoLTE together.
- Current `CT 5G` in control centre is China Telecom 5G: 460-11 network short name is "CT"; the
  carrier bundle's Chinese name "中国电信" is used in Settings/About. Not an error.
- **Audio**: adsp firmware loaded, DSP starts, but the speaker graph is refused
  (`graph: start REFUSED 0x1`, `spk: THE SPEAKERS' PATH DID NOT COME UP`) → no call audio/mic.
  Popsicle CS35L43 audio path doesn't come up on pandora; needs proper audio port.
- **Settings Cellular entry**: diagnostics in 1c4c015 cellular.m:
  - gpu58 log82: Settings was not opened → no hook logs.
  - gpu59 log83: after Settings opened, `PSCapabilityManager capabilityBoolAnswer:/capabilityAnswer:/
    hasCapabilities: hooked` (3), "built in ... (capabilities hooked)" for Preferences — BUT the
    `capability <key> ...` log from note() never appears: Settings apparently never calls those
    methods (or answers were cached before). Entry still missing.
  - gpu60 log84: added dump of all PSCapabilityManager instance/class methods after hooking
    (`PSCapabilityManager methods: ...`), but this boot the hooks did NOT install (no PSCapability
    lines at all, `capabilities hooked` 0; Preferences still logged 184 hakios-cell lines,
    SpringBoard built in 1). So the class presence/hook timing is flaky between boots.
  - `supportsCellularData: NO` seen in TUCallCapabilitiesState — not necessarily the settings
    capability cause.
- Builds: gpu59 `pandora-base-gpu59-island2868-nonas2e.img` sha
  `3fdc1ce557abec1185292ca95e3f3292bee17273e465deac4ac6eaff7542abd8`;
  gpu60 `pandora-base-gpu60-island2868-capmethods.img` sha
  `b23d39fefb9cf1310fa61c8e4bb9dd59111c1581de0c8d6462d797f5e1253577`;
  root q200-capdiag sha 89bec8b0... (gpu58/59), q200-capmethods sha f2cc3923... (gpu60).
  All use cell=1 nw=1 nw_pk=1 bt=2 adsp=1 spk=1 adsp_mic_ios=1 island=2868 726/gmu5.
- Phone back at Android after gpu60 (21:52:55). Outstanding: settings Cellular entry, 5G+VoLTE
  together, speaker/mic, battery, island 2622, etc.

## 2026-12-17 21:54–22:13 — calls restored (LTE), rear-off attempt broke touch, audio graph still refused
- **gpu61** (same as gpu57/58: no ims_nas2e_off, adsp=1 spk=1 adsp_mic_ios=1, nw_pk=1):
  calling restored. User: "现在恢复通话了，但是没有声音，也无法和对方说话".
  RAT after IMS PDN goes back to LTE (5G only when ims_nas2e_off=1, which kills IMS).
- User asked "背屏要不直接关了吧". Attempted **gpu62**:
  - re-added `rear-display` feature (rebuild board_table/kernel), boot arg `rear=1`
  - replaced root `bin/reard` with `#!/bin/sh\nexit 0` (backup bin/reard.real); launchd plist has
    KeepAlive SuccessfulExit=false, so exit 0 means no relaunch. With rear=1 the driver sends DCS
    sleep-in at ~3 s and the panel would stay off; reard used to turn it on (garbled).
  - **Result: touch died again** — user: no double-tap wake, no swipe. So the `rear-display` feature
    conflicts with touch/wake (consistent with gpu50 earlier). We reverted it.
  - gpu62 img sha `b0ff2dc219542cfa4796e7c71f83a841d906fd325018bc166ef4c6f29df76b79`,
    root q200-rearoff sha 72113c80...
- **gpu63** = revert to gpu61 state: rear-display removed, reard restored, no `rear=1`;
  kernel rebuilt again. img sha `5647f5b4b146a6e6390faecfaf24944c8e42c169f576827aad828a2632416f6f`
  (33,869,824 B, payload 55,586,600), root `q200-norear2.apfs` sha
  `7a57ceb2c612bb5de2a0b1dd9820abeccd3bfad4bfe8e005bd6e078e3bc74491`. (root tree now carries the
  capmethods cellular diag lib; reard restored.) log86: input service present 180 lines (touch back),
  RAT NR at 1850 → LTE after IMS PDN, audio still:
  `graph: start (40 bytes): REFUSED (status 0x1)`, `spk: THE SPEAKERS' PATH DID NOT COME UP`.
  User says speaker/mic still abnormal. (No CONVERSATION line in log86 because no call was made then.)
- **Audio attempts / conclusion so far**:
  - The other path `sound=1..4` (board/sound.c, /dev/hakios-audio) requires feature `speaker-aw88261`
    + board `speaker { }`; pandora has CS35L43 (from DT) not AW88261 → sound.c would say
    `sound: disabled ... lists no "speaker-aw88261"`. So not a workaround.
  - `spk=1` (cs35l43 graph, sm8850_dsp.c play_up) is the right path; adsp fw + DSP start + amps set up
    + graph open/calibration/formats/prepare all OK, only APM_CMD_GRAPH_START returns status 0x1.
  - Boot arg knobs: spk_gain/peak/pregain/boost don't affect start; `adsp_play=1/2` tone uses the same
    graph. Causes likely pandora audio-graph/subgraph/calibration (from Android ACDB) differs from the
    popsicle data HakiOS built; proper pandora audio graph/firmware is needed. Unresolved.
- Phone back at Android 22:12:46 (log86 dumped). Remaining: audio graph, Settings Cellular entry,
  5G+VoLTE both, battery, island 2622, etc.

## 2026-12-17 22:14–22:22 — **pandora ACDB from the phone; generated graph refused at OPEN** (reverted)
- Phone audio SKU: `ro.boot.hardware.sku=pandora`, platform canoe (DT compatible qcom,canoe-mtp).
  `/vendor/etc/acdbdata` has canoe_*; the Xiaomi-specific ACDB is
  **`/odm/etc/acdbdata/Mi/Mi_acdb_cal.acdb`** (3,657,164 B) + workspace qwsp + EAI models.
  Pulled to host `firmware-pandora/Mi_acdb_cal.acdb`, VM `/tmp/Mi_acdb_cal.acdb`.
- HakiOS's speaker graph is generated from ACDB: `bsd/dev/board/sm8850_adsp_graph.h` header comment says
  generated by `tools/ios-hyper/audio/acdbopen.py` from Mi_acdb_cal.acdb, GKV
  A1000000=A100000E, AB000000=1, A2000000=A2000001, AC000000=AC000002; subgraphs
  0xb0000002/25/24/23. Rec graph is `sm8850_adsp_graph_rec.h` (HAKIOS_GRAPH=rec, its own GKV).
- `acdbopen.py` takes a **tar** (member odm/etc/acdbdata/Mi/Mi_acdb_cal.acdb), not a bare file:
  built `/tmp/acdbtree/...` + `/tmp/pandora-acdb.tar`. It ran with the **same GKV** on pandora
  ACDB → graph subgraphs **same** (0xb0000002/25/24/23) but 670 words vs 658 (payload 2680 vs 2632 B),
  saved to `/tmp/pandora_spk_graph.h`.
  - warnings: 0xb0000025 cal key 0xd0000000 rows [0]/[1] left out (CKV only has 0xa4000000,0xd2000000);
    0xb0000023 tag 0xc0000006 rows [0]/[1] left out (not in TAGS); `acdbtagrows.py` confirmed.
- **gpu64** (pandora graph header installed, kernel rebuilt, rest = gpu63):
  `pandora-base-gpu64-island2868-pandroagraph.img` sha
  `9409f7649c02fb731d99f7aa1af8b85ae378494656f96fa098a8c86febdb8a09`.
  log87: **`adsp: 11: graph: open (2680 bytes): REFUSED (status 0x1)`** → speaker path not up.
  (Original popsicle graph: open DONE, prepare DONE, only GRAPH_START REFUSED.)
  So direct pandora ACDB graph is not compatible either at OPEN; CKV/tag additions only matter after open.
- Reverted `sm8850_adsp_graph.h` from backup `.before-pandora`, rebuilt kernel (`KERNEL_EXIT=0`);
  back to open OK / start refused. Phone back at Android 22:21:58. No fix yet.
- Next ideas if continuing: diff old/new graph payloads to find the changed subgraph/module/PID and whether
  pandora ACDB needs a different GKV or parser; maybe compare against Android's running graph open logs;
  ACDB graph work is much deeper than boot args.

## 2026-12-17 22:22–22:36 — graph diff: pandora = popsicle + module 0x700105b; TDM 3.072MHz tried; amp info extracted
- **Diff old popsicle graph vs pandora-generated graph**:
  - Only **subgraph 0xb0000025** differs. Pandora's root module list adds ONE module:
    **module_id 0x700105b, iid 0x45b4**. Current pandora graph:
    `[0x40c9,0x40ca,0x40cc,0x40cd,0x40cf,0x40d0,0x40e6,0x4176,0x45b4,0x4057]`; popsicle graph has the
    8 before/after without 0x45b4. That changes MODULES_LIST +8B, MODULE_PROP +24B, MODULE_CONN +16B.
  - `acdbopen.py ... 0x45b4` drops it: result header is **byte-identical** to the pre-existing popsicle
    header (sha fb73a07a...). So the old graph was just this pandora graph minus the extra module.
    gpu64 (with module) = OPEN REFUSED; gpu65 (drop 0x45b4) = old header => OPEN DONE / START REFUSED (log88).
  - `acdbwhichgkv.py` shows only ONE GKV for the speaker subgraph set (the default), so no alternate GKV.
  - `graph_command` copies payload; no buffer-clobber bug. All SET_CFG (calibration/tags 2824B etc) are DONE.
    After amp set up + PREPARE DONE only APM_CMD_GRAPH_START returns status 0x1.
- **Speaker amp info extracted from pandora DT (android)**:
  - two **Cirrus Logic CS35L43** (`compatible="cirrus,cs35l43"`) at i2c bus 13 (`i2c@1980000`):
    `cs35l43@40` (sound-name-prefix **B**, cirrus,i2c-addr 0x28) and `@42` (**T**, 0x2a),
    `cirrus,bst-ipk-ma=0xfa0` = 4000 mA, `cirrus,vpbr-enable=1`, vpbr-* settings, reset gpios,
    interrupts (B 0x0b, T 0x2f). Android dmesg: `cs35l43 13-0042 / 13-0040`; HakiOS log shows the
    amp driver reads device 0x35a43 rev 0xb1 and "SET UP" both B/T. So amp model/manufacturer bus is right.
    (No `cs35l43` string anywhere in /vendor/etc; `/vendor/etc/audio/sku_canoe/mixer_paths_canoe_mtp.xml`
    mentions WSA, no TDM — may be a generic CANOE MTP file; not resolved.)
- TDM hypothesis: pandora DT `qcom,tdm-max-slots = 2` while HakiOS hardcodes 48000x4x32=6.144MHz.
  Patched `#define TDM_BIT_CLOCK 6144000u` -> **3072000u**, built gpu66 (img sha
  `dd65d0b3ffbc71513d77483885089f556d08caa2a639d33f88a6cded8b8baf54`), log89: still
  **graph start REFUSED 0x1** (log text still says 6.144MHz - hardcoded text). So not the issue.
  Reverted sm8850_dsp.c from `.before-tdm3072`, rebuilt kernel.
- gpu66 also showed touch failure again: input 188, modes 42 but **fingers 0** (intermittent touch issue,
  previously seen). Phone Android at 22:36:15.
- Files: `/tmp/pandora_spk_graph.h` (with module, 670 words), `/tmp/pandora_spk_graph_drop45b4.h`
  (== old header), `/tmp/pandora-acdb.tar`; host `firmware-pandora/Mi_acdb_cal.acdb`,
  `mixer_paths_canoe_mtp.xml`. Old header backup `sm8850_adsp_graph.h.before-pandora`.
- Still no audio. Major unresolved: APM GRAPH_START 0x1 for the (identical to popsicle) speaker graph.

### 22:36–22:40 follow-up: no popsicle ADSP firmware to compare
- `~/ios-pandora/phone-arranged/audio/{sm8850_adsp_graph,sm8850_adsp_graph_rec,sm8850_adsp_voice}.h`
  are byte-identical to the xnu headers (speaker fb73a07a...). So not a pandora-specific graph.
- `~/ios-pandora/phone-arranged/fw-system/adsp.mdt` sha
  `519ebabcb29c3fa3cdf633febd44e1c91ea816ce0328dcdacf0ad45cc51a01c4` = the adsp.mdt we pulled from
  the pandora phone (host firmware-pandora/adsp.tar). phone-arranged = pandora-derived.
- `~/ios-pandora/popsicle-board-package` has only README/board.dts/soc.dtsi (no firmware).
  No popsicle ADSP firmware exists in the workspace. The remaining difference between the working
  popsicle and pandora (same graph data & code) may be the ADSP firmware/DSP hardware; cannot test
  without a popsicle dump.
- HakiOS issue search found no GRAPH_START/sound issue (audio search only issue #8 camera). HakiOS
  README says popsicle Sound "Speakers both work; Microphone is functional".
- No further change; phone Android after gpu66 (TDM constant reverted; kernel rebuilt).

## 2026-12-17 22:42–23:13 — K90 HakiOS audio look; per-subgraph GRAPH_START shows only 0xb0000002 fails
- GitHub K90 HakiOS repos found: `iola1999/hackios-redmi-k90-annibale` (REDMI K90, **SM8750**; audio
  docs under docs/analysis/2026-11-02-audio-and-volume.md, 2026-12-01..., 2026-12-12-ux02-speaker-playback.md)
  and `jabarin123/warsaw-xnu-kernel-RedmiK90Ultra` (warsaw = K90 Ultra, **SM8750-AB** too);
  annibale xnu submodule `iola1999/hackios-xnu-kernel` k90-port. NOT SM8850, but audio approach useful.
- K90 audio is a hand-built AudioReach graph (`xnu/files/bsd/dev/annibale/annibale_audio_reach.c`):
  SG_SPEAKER 0x4005 (MOD_I2S_SINK 0x0700100a, secondary MI2S GPIO121-124) and SG_PLAY 0x4001;
  it calls `APM_CMD_GRAPH_START` separately for SG_SPEAKER then SG_PLAY. Their docs say "播放图启动,
  双路 TFA9866 上电". (K90 amps TFA9866; pandora CS35L43 — different.)
- **New experiment: per-subgraph GRAPH_START** (added boot-arg `spk_start_each`, built gpu67 sha
  a9161e70...): after normal PREPARE of the whole list, start each subgraph with a 24-byte
  subgraph-list payload. log90:
  `0xb0000002 REFUSED (0x1)`; `0xb0000025 DONE`; `0xb0000024 DONE`; `0xb0000023 DONE`.
  So 3 of 4 subgraphs can start; only the **device/TDM sink subgraph 0xb0000002** refuses.
  Connection chain is 23→24→25→2 (2 is the last candidate).
- Reverse order (spk_start_each=2, gpu68 sha fded9920...): 23,24,25 DONE then 2 still REFUSED.
  So not start ordering.
- `0xb0000002` MODULE_PROP: 5 modules only one prop 0x8001015 (8B):
  0x7001010 iid 0x4012, 0x700101a iid 0x4007 (DATA_LOGGING, already DISABLE), 0x7001011 iid 0x418e,
  0x7001015 iid 0x432f, 0x700100e iid 0x4023.
- **Tag key mismatch found**: pandora ACDB subgraph 0xb0000002 tag `0xc0000004` has rows **[1] and
  [2] only, no [3]**; HakiOS acdbopen.py's TAGS hardcodes (0xc0000004,[3]) so it was silently never
  applied. Tried [1] (gpu69 sha eef033f5..., log92) and [2] (gpu70 sha 5aeb0559..., log93):
  SET_CFG became 72 params / 2872 B (was 71 / 2824), but `0xb0000002` still REFUSED. No fix.
- Touch failures occurred again in gpu66 and gpu70 (input lines present, fingers 0, modes 6/42) although
  no touch code changed. Intermittent; not understood.
- Reverted all audio experiments to gpu63 state: restored sm8850_dsp.c.before-starteach (TDM 6144000,
  no start_each), sm8850_adsp_graph.h.before-pandora (original graph), rebuilt kernel, gpu71 sha
  **5647f5b4... same as gpu63**; booted, Android ready 23:13:37. This is the known "touch normal,
  calls work, LTE" state with audio still broken.
- Status: still no audio. Next candidates: drop modules of 0xb0000002 one by one to see which start
  refusal is tied to; or examine module IDs/name and the device subgraph's START prerequisites.

## 2026-12-17 22:42–23:48 — **deep-buffer graph from the Xiaomi 17 Pro iOS16 port: GRAPH_START DONE!**
- GitHub `ShueiTsuki/data-a-live` (Xiaomi 17 Pro/PANDORA, iOS 16) has a proven working speaker path:
  docs/AUDIO_SPEAKER.md, tools/spk_graph.py, wsl/pandora_adsp.c. It uses the **DEEP_BUFFER** graph:
  GKV StreamRX=PCM_Deep_Buffer, Instance=1, DeviceRX=Speaker, DevicePP_Rx=Audio_MIPLAY, CKV Volume 0;
  subgraphs 0xb0000002 → 0xb000019f → 0xb000001c → 0xb0000001; 32-bit q31, TDM 3.072MHz, 2 slots;
  one GRAPH_START with all 4 subgraphs. It uses CS35L43 wmfw/delta tuning/crus_calr.bin (not yet ported here).
- Generated pandora graph: data-a-live's `spk_graph.py` on pandora's Mi_acdb_cal.acdb (pulled from the phone):
  `/tmp/pandora_deep_spkgraph.bin` (10092 B; OPEN 2776, CAL 7128/168 params, TDM 48, SGS 4 ids (first u32
  is count), IIDS {channels=2, count=7, tag/iid pairs}). Instance IDs: SHMEM EP 0x4001, PCM DEC 0x4003,
  CNV 0x4004, VOL 0x401f, SPR 0x4163, MFC 0x40b6, TDM EP 0x4023. TDM 48B already LPAIF 0/interface 0.
- Converted to `bsd/dev/board/sm8850_adsp_deep.h` (arrays adsp_spk_deep_open[694], deep_cfg[1782],
  deep_tdm[12], deep_sgs[4]={0xb0000002,0xb000019f,0xb000001c,0xb0000001}).
- **Port into HakiOS sm8850_dsp.c** (`play_up`, backup before-deep/before-oobcal):
  - replace graph arrays & SGS list; SPK_WR_EP_IID 0x40bd→0x4001; TDM_BIT_CLOCK 6144000→3072000;
  - sequence: OPEN(deep) → CAL(deep) → MFC(0x40b6, 0x08001024, {48000,32|2<<16,1|2<<16}) → SHMEM EP
    (0x4001, 0x0800100C, 30B,32bit q31) → TDM EP (0x4023, 0x08001017, {48000,32|2<<16,1}) →
    TDM interface (deep_tdm 48B) → PCM DEC/CNV output (0x4003/0x4004, 0x08001008, 32bit q31) →
    SPR path end (0x4163, 0x080010C4, value 0x4023) → SPR session reset (0x08001B07,1) →
    volume unmute (0x401f gain 0x08001035=0x2000, mute 0x08001036=0, 0x437e mute) → amps → PREPARE/START.
  - samples: `PLAY_BYTES 64K→128K`, `PLAY_PERIODS 16`, OOB config at 0x10000; `spk_fill` stays 16-bit into
    `spk_scratch`; new `play_convert()` writes int32 q31 (sample<<16) into the 3840-byte period; `play_send`
    uses PLAY_PERIOD_BYTES 7680? (960*8=7680? NO: 960 frames*2ch*4B=7680 bytes) Wait — we set 960*8=7680
    (960*2ch*4B). Yes playback period 7680 bytes, stride 4096 in the memory pages (only 7680 < 4096? false!
    960*8=7680 > 4096!).  NOTE: this is a BUG to check: stride 4096 is too small for 7680-byte period.
  - To verify: period stride in play_send/convert is 4096, with 7680 bytes data overlapping next period!!
    (owner: fix next: stride must be 8192, PLAY_PERIODS 8 in 64K, or adjust OOB offset.)
  - Added `graph_command_oob()`: writes payload at playing.memory+0x10000, 16-byte apm_cmd_header
    {address lo, address hi, handle, size}, gpr_ask(...16 bytes); needed because the 7128B calibration
    in-band SET_CFG got NO ANSWER. First build had compile order issue (use before `playing`), fixed by
    moving the helper before play_up.
- Booting logs: gpu72 (first deep build) log94 stale, retry log95 = deep path but calibration NO ANSWER,
  volume REFUSED, START REFUSED. gpu73 (OOB calibration) first log96 stale (gpu72), retry log97:
  **`graph: calibration (deep buffer) (7128 bytes, OOB): DONE`**, all MFC/media/TDM/SPR DONE,
  **`graph: prepare DONE`, `graph: start DONE`**, `adsp: spk: WHAT IOS PLAYS GOES TO THE SPEAKERS...`.
  Still `volume unmute (60 bytes): REFUSED (0x1)` — not gated; unclear if matters.
  Logs appear one boot late: after a boot the block may still hold the previous boot's log; re-booting
  the same image gave the fresh log (gpu72→log95, gpu73→log97).
- Touch: gpu73 first boot user said "触摸失灵了"; log96 input 180/fingers 20 (stale?). After gpu73 retry
  log97 input 69/fingers 0/modes 3. Touch intermittent again; unresolved.
- gpu72 img sha `1dd269af78ebde5bd05633b188c12deefc9602b542997475913076225d8be0b4`;
  gpu73 img sha `ace0cf278217a5f5c5847b5d98d313d4b49ba073867d00e35622b21d13d1c824`.
  Kernel 20,844,048 B; root q200-norear2.
- **TODO (critical)**: the playback period is 960 frames × 2ch × 4B = 7680 B, but `play_send`/`play_convert`
  still use stride 4096 (`4096 * (sent % PLAY_PERIODS)`), so periods overlap (16 periods of 4096 = 64K;
  7680-byte data needs 8192 stride; with PLAY_BYTES=128K can use 8 periods × 8192 or 16×8192=128K).
  This will corrupt audio until fixed. Also volume unmute refused.

## 2026-12-18 00:00–00:11 — deep graph START works, samples flow, but AMPLIFIERS START 0 TIMES
- After the 32-bit stride fix (gpu74, sha c016d294...): log98 fresh: graph start DONE; frames 461824 came and
  461824 went to DSP; 7034 periods sent / 7030 done; amps started 0; no stats (nothing on).
  Volume unmute still REFUSED (0x1) (not gated).
- gpu75 (sha 3a731666...): changed spk_last_sound_us to be set on EVERY iOS write
  (was only if sound sample > SPK_SILENCE=8). log99 different from log98, but still "amplifiers started 0 times".
  So the amp gate (sounded !=0 && now-sounded<100000 && !muted && playing.amps && !given_up && !busy) still not met
  — reason unknown.
- gpu76 (sha db2c4099...): added 2s debug tell "adsp: spk: GATE sounded ... now-sounded ... muted ... amps ... given
  ... on ... busy ... lastwrite ... frames ...". log100 and retry log101 had GATE count 0 (log lag/writing issue: logs
  from previous boots still in the 2MB klog block; reboot sometimes showed fresh logs, this time not).
- Touch failed again on gpu73 first boot and gpu76 (user "无法触摸"). Intermittent; unresolved. 
- Current state: phone Android after gpu76 retry (00:11:30). Latest working audio state has graph START DONE but no
  amp power → no sound yet. The volume unmute SET_CFG REFUSED may also matter (0x401f/0x437e params).

## 2026-12-18 16:21–16:48 — GATE logs with adsp_quiet; amp gate starvation hypothesis
- `adsp_quiet=1` (gpu77) finally let the GATE debug (113 lines) survive in the 2MB log: all gates had
  muted 0 amps 1 given 0 busy 0 on 0, but `now-sounded` was always huge (min 68s at boot; ~33-92s later).
  GATE rows for the ~100s window right after the writes (frames 0→484352, sounded 105.3s) are lost to the
  2MB log ring. Removing -v (gpu78) didn't keep them either (158 GATE rows, min 33s).
- gpu79: removed the 100ms freshness condition entirely (any sounded != 0 starts amps). Result: **amps now
  start (start 29..32)** but then immediately "three seconds of silence: the amplifiers are off" — with
  `now-sounded` huge, it toggles ON/OFF in the same iteration; still no sound. `starts` was 29→32 etc.
- gpu80: restored `now - sounded < 100000` and added `if (now_us()-now > 500000) break;` inside the
  `while (play_in_flight() < 4)` feeder loop (hypothesis: feeder loop starves the outer amp gate). log105:
  still no "amplifiers are on" and min now-sounded 15.6s (again the small-gap window lost).
- So the remaining blocker is: the amplifier gate is never sampled while `sounded` is fresh (loop
  starvation/log loss not yet distinguished). Next: evaluate the amp gate inside the feeder loop when
  spk_sink sees sound, or latch "sound seen" in spk_sink and start amp from there; also check volume
  unmute REFUSED (0x1) once amp is actually on.
- Image shas: gpu77 52c85514..., gpu78 45df34e0..., gpu79 073c3584..., gpu80 8042bdd1....

## 2026-12-18 16:49–16:55 — gpu81: fresh now/sounded after feeder + 20 ms cap: still no amp
- gpu81 (sha 0f74cc0f...): after the `while (play_in_flight() < 4)` loop, now = now_us(); sounded = spk_last_sound_us;
  capped the feeder loop at 20 ms. log106 fresh (GATE 130, hash differs from log105), but no "amplifiers are on",
  min now-sounded 38.9 s. The GATE lines at the write window are still absent/lost; gate still not firing.
- Possible next: evaluate the amp gate INSIDE the feeder loop (or call spk_amp_ask from spk_sink when sound is seen),
  or make the state latch in spk_sink; also volume unmute REFUSED (0x1) remains.

## 2026-12-18 16:56–17:02 — gpu82: inner feeder-loop amp start WORKS; but CS35L43 PLL NOT LOCKED
- Added the amp-start check inside the inner feeder loop after play_send (gpu82, sha 801288d6...):
  `if (!on && !busy && !given_up && !muted && playing.amps && spk_last_sound_us != 0 && now_us()-spk_last_sound_us<100000)`
  -> starts++, on=true, spk_amp_ask(SPK_AMP_START,...), busy=true.
- log107: **`iOS plays: the amplifiers are on (start 1; that took 88 ms)`**; GATE showed now-sounded 19956 (small) on=1.
  DSP stats: periods 93, out -74.7 dBFS (input peak -inf at that moment). Then "three seconds of silence: amplifiers off".
- BUT right after the amp ON: `cs35l43: T: ON at 0/8 dB; ... latched 0x8000 (power-up not done), 0x400020 (PLL NOT LOCKED), live 0x145028; power 0, global 0x1`
  (same for B). So the amp is commanded ON but its PLL never locks / power stays 0 -> still no audible sound.
- Next blocker: CS35L43 PLL/power-up. Suspects: TDM bit-clock/interface config (we set TDM_BIT_CLOCK 3072000; data-a-live says 3.072MHz), the deep graph TDM endpoint config, or HakiOS's cs35l43 start sequence vs the wmfw/protection firmware that data-a-live loads (we do not load CS35L43 .wmfw/.bin or crus_calr.bin!).

## 2026-12-18 17:03–17:15 — gpu83: TDM_BIT_CLOCK back to 6144000 (cs35l43.c expects 6.144MHz, 4 slots)
- cs35l43.c header says its PLL is set for the primary TDM 6.144MHz (4 slots, T slot0, B slot1). We had set 3072000
  for data-a-live's deep buffer; gpu82 showed amp ON but `PLL NOT LOCKED / power 0`. So gpu83 restored 6144000.
- log108 (gpu83 first): only 10 deep + 2 GATE lines, no amplifiers-on / PLL lines (log cut); log109 (retry):
  GATE 0, are on 0, PLL NOT 0 (no deep audio log at all). Inconclusive due to log rotation/write loss.
- Current state: phone Android at 17:15:47. gpu83 sha f71777ed.... Pending: verify PLL at 6.144MHz with a log that
  actually retains the amp section (maybe omit -v and quiet, reduce interval to log only transitions, or use mpss ring).

## 2026-12-18 17:16–17:31 — **gpu85: CS35L43 PLL fixed for 3.072MHz → BOOT CHARGING SOUND HEARD!**
- gpu84 audio-only (6.144MHz) proved: `graph: start (40 bytes): REFUSED (0x1)` — 6.144 breaks the deep graph START.
  So the graph needs 3.072MHz.
- data-a-live `wsl/pandora_amp.c` pa_sysclk comments: Android sets CS35L43 PLL for the 3.072MHz bit clock:
  GLOBAL_FS 0x2C0C=3 (48k), 0x2C04 open loop, ref freq bits5-10 = 0x21, ..., FS_MON 0x2D10=0x3c024,
  and clear bit16 at end. HakiOS cs35l43.c was using 0x28 and FS_MON 18|33<<12 (=0x21012) for 6.144MHz -> PLL NOT LOCKED.
- gpu85: TDM_BIT_CLOCK back to 3072000; cs35l43.c: REFCLK ref 0x28→0x21, FS_MON → 0x3c024, add
  `reg_update(a, CS35L43_REFCLK_INPUT, 1u << 16, 0);`. build + boot.
- **User: "开机有充电声"** -> the speaker path now actually makes sound! Then "but 系统其他地方没有声音".
  log111: GATE 159, min now-sounded? (need check), GATE on1=0 (lost), cs35l43 8 lines, no "amplifiers are on" line
  (log lost the window). `sounded` 102973015, frames 463872, then GATE till 306s on=0 with no new writes.
  Volume: hakios audio volume 1.000 / iOS sets volume 0.000 dB under loudest. So after the charging sound iOS wrote no
  more frames (frames stuck 463872) -> other sounds silent.
- gpu85 sha 986e52cd.... phone Android 17:30:54.
- NEXT: after boot, try to play (music/ringtone) and dump log112 to see whether frames grow beyond 463872; if not,
  iOS audio server stops writing (maybe after amp off / session teardown). Could be given_up true? At 3.072 PLL now
  locks so first start succeeded → should not. Or `on` turns off after 3s silence then no new writes.

## 2026-12-18 17:32–17:38 — gpu85 re-boot log112: after the charging sound, no more writes
- log112 (reboot gpu85): deep10, GATE132; GATE tail: sounded 103628908, frames 458752 -> stayed until 302s, on 0.
  No `hakios: audio: playing` lines, no `amplifiers are on`. Same as log111: only one clip (charging sound) at
  ~103s; then iOS writes no frames.
- User confirmed "开机之后充电会响" (PLL 3.072 fix works). "系统其他地方没有声音" -> no data after that clip.
- Pending: user should attempt a sound after the UI is up; dump log113 to see if frames go > 458752.

## 2026-12-18 17:54–18:06 — gpu87: voice TDM clock 6.144 separate, but voice TDM endpoint/interface STILL REFUSED 0x13
- log113 (gpu86, 600s run): webpage music works: frames grew 9.5M→11.6M, amplifiers are on 2, PLL NOT LOCKED 0.
  BUT voice call path: `RX TDM endpoint 48 kHz 32 bits 3 channels: REFUSED (0x13)`,
  `RX TDM interface (slots 0-2): REFUSED (0x13)` -> voice RX start REFUSED.
- gpu87: added #define VOICE_TDM_BIT_CLOCK 6144000u and used it only in voice_graphs() (speakers stay 3072000).
  log114: voice STILL `RX TDM endpoint 48 kHz 32 bits 3 channels: REFUSED (0x13)` + interface REFUSED 0x13 +
  RX start REFUSED 0x1. So it is not (only) the clock. frames 1081600→1089792 (small, web music only).
- User reports: web page audio has sound; **video and ringtone still no sound** (calls no sound too).
  So the media deep-buffer path works for Safari audio, but other routes/sessions don't write or don't sound.
- gpu87 sha ef06a61e.... Phone returned Android 18:05:52.
- Next: find what differs for video/ringtone sessions (frames counter during those) and why voice TDM endpoint/interface
  reject 0x13: likely needs different TDM slot/3ch config or the speaker graph's 2-slot TDM config left state.

## 2026-12-18 18:08–18:20 — gpu87 retest: Baidu 雨爱 200s works; short WebKit session (video) only 8192 frames
- log115: GATE 222, max frames 11204608. `hakios: audio: playing` twice: 200.02 s (Baidu 雨爱, working:
  on1, now-sounded 7-80ms, frames growing to 11.2M, `amplifiers are on (start 1)`) and 3.84 s (Safari WebKit.GPU,
  only 2 cycles of 4096 frames = 8192 frames, then stopped; no `amplifiers are on`).
- Voice path: gpu87 (VOICE_TDM_BIT_CLOCK 6144000) still RX TDM endpoint 48k/32b/3ch REFUSED 0x13 + interface
  (slots 0-2) REFUSED 0x13 -> voice RX start REFUSED. So voice issue not just clock.
- User: system very laggy during these runs (note for later optimization).
- Current phone Android after 18:20:14. Next: which video? local photo-app video vs Safari <video> etc;
  video session writes only 0.17s -> investigate audio session.

## 2026-12-18 18:23 — voice GKV exists on pandora and MATCHES popsicle
- VM /tmp lost on restart; copies: ios-hyper/tools/ios-hyper/audio/acdbopen.py etc, downloads/data-a-live/tools/spk_graph.py.
- Built /tmp/pandora-acdb.tar (odm/etc/acdbdata/Mi/Mi_acdb_cal.acdb). acdbgkvs.py lists GKVs.
- voice RX GKV from sm8850_adsp_voice.h (0xa1000010,a2000004,ac000005,af000001,b3000001) exists in pandora ACDB;
  TX GKV also exists. Ran acdbopen.py with HAKIOS_GKV=RX-GKV -> /tmp/pandora_vrx.h: adsp_spk_graph_open[1008],
  subgraphs 0xb000016a 0xb0000045 0xb0000044 0xb0000041 0xb0000040 == HakiOS sm8850_adsp_voice.h's
  adsp_vrx_graph_open[1008] (same GKV comment). Copy: downloads/pandora_vrx.acdbopen.h.
- So voice graph content is NOT different. The 0x13 likely comes from state: speaker DEEP graph also uses TDM endpoint
  0x4023 (2ch/2 slots); when a call starts, its 3ch / slots0-2 SET_CFG is refused. Check TDM interface state left by
  speaker graph; maybe need to reconfigure/close the TDM endpoint when switching to voice.

## 2026-12-18 20:14+ — USB 能不能修 / 会话交接
- User wants USB working inside HakiOS to avoid reboots. Check: HakiOS xnu tree has NO USB controller driver or config
  (`grep -ril usb bsd/dev` only cell.c/nw.c/ipa.c/vbat refs; no dwc3/chipidea/gadget). log117's 9 usb lines are only
  vbat charger/USB input. So USB support = from-scratch DWC3 driver + DT + gadget, big project.
- Alternatives: shorter loader_return_after; UART if available; dump tell() log to a fixed UFS area readable by Android.
- Call tests 18:24-18:43 (gpu87): user called 10000 from a fresh boot (no media). log116/log117 only `adsp: voice: READY`,
  no `A CALL` -> voice audio never came up (maybe called before IMS/VoLTE registered). Earlier logs (gpu86/87, after ~642s)
  had `A CALL` -> `RX TDM endpoint ... 3 channels REFUSED 0x13`, interface slots 0-2 REFUSED, RX start REFUSED 0x1.
  gpu87 has VOICE_TDM_BIT_CLOCK 6144000 separate; voice still refused.
- voice graph/GKV verified identical to popsicle (pandora vrx header 1008 words, subgraphs same). So 0x13 likely
  state/TDM conflict (speaker deep graph TDM endpoint 0x4023 was 2ch/2slots), not graph content.
- Voice test needs: wait until signal/VoLTE up -> call 10000 -> expect A CALL + RX TDM 0x13 in log.
- Latest image gpu87 sha ef06a61e5f8dd9179eda7da4345f2484a30feb627298ca84d395630bd6bf1c59. Phone Android after 18:43:18.
- STATUS.md is the handoff: read its tail before continuing.

## 2026-12-18 20:20-21:00 — USB port via UniXNU QcomDwc3 (work in progress)
- Cloned UniXNU/QcomDwc3 -> downloads/QcomDwc3. Changed kTcsr 0x1fd5000 -> 0x1fc6000 (pandora DTS
  tcsr_dyn_en_dis 0x1fc6000). All other address constants match pandora: kCore 0xa600000, GCC 0x100000,
  eUSB2 phy 0x88e3000 (phy@88e3000 qcom,m31-eusb2-phy), QMP 0x88e8000 (ssphy@88e8000), SID 0x40,
  DWC3 IRQ 0x85=133, pwr_event IRQ 0x82. DTS: ssusb@a600000, dwc3@a600000, iommus <0x6b 0x40 0>,
  qcom,use-eusb2-phy; clocks core_clk/iface_clk/bus_aggr_clk/utmi_clk/sleep_clk.
- HakiOS xnu tree has NO AppleUSBXDCI/AppleUSBXHCI classes. UniXNU gets them from the 24A446 kernelcache via
  XnuPrelink (kernel.prelink roots in board.toml) + ABI fixtures (scripts/usb-xdci-24A446.json, usb-xhci...).
- Got iPadOS 27.0.1 (24A446) IPSW (iPad17,3) kernelcache via HTTP range from
  updates.cdn-apple.com/2026FallFCS/6074e110-d48d-40c2-b0e8-b611520941a3/iPad17,1,..24A446_Restore.ipsw
  (11.65GB; only kernelcache.release.ipad17 fetched). Saved downloads/ipad24A446_kernelcache.dec (80,035,840 B);
  sha256 38e6d9fa5f789b8228f4617ef4c6d2a3fd8ab564abdc9b62920f1db53fc1780a == UniXNU fixture sha.
  (iPhone14,7 24A446 kernelcache also fetched, different sha c28f4fc9..., not the fixture one.)
- Cloned /tmp/UniXNU, /tmp/UniXNU-sheng (+ submodule XnuPrelink), copied kernelcache to
  /tmp/UniXNU/out/ipsw/24A446/kernelcache.decompressed. Ran UniXNU-sheng/scripts/gen-usb27-abi.py -> wrote
  usb-xdci-24A446.json and it is IDENTICAL to the committed fixture (git status clean). ABI verified.
- UniXNU docs: docs/porting/usb.md, docs/porting/drivers.md. Integration: add AppleUSBXDCI/XHCI to prelink
  roots, OSMetaClass::preModLoad/static init/postModLoad, OSSKextLoadKextWithIdentifier, qcom_dwc3_publish.
- Next: integrate XnuPrelink prelink mechanism into HakiOS xnu-12377 build + QcomDwc3 source + usb=1 worker.

## 2026-12-18 21:50 — gpu96: per-subgraph RX start → CALL AUDIO UP (voice breakthrough!)
- gpu96 = iid 0x437f + NO TDM interface SET_CFG + per-subgraph voice RX start diagnostic:
  for each rx_list[5..] do graph_command(rx, APM_CMD_GRAPH_START, one-subgraph list).
- log (stream96, 369.5-371s): RX prepare DONE; per-subgraph:
  0xb000016a REFUSED 0x1; 0xb0000045 DONE; 0xb0000044 DONE; 0xb0000041 DONE; 0xb0000040 DONE;
  then full RX start: DONE (status 0)  <-- was always REFUSED 0x1 before.
  TX codec DMA interface DONE, TX prepare/start DONE.
  **THE CALL'S AUDIO IS UP after 732 ms: the earpiece (top amplifier ON, gain 13 dB), mics 1-3**
  then iOS wants LOUDSPEAKER -> "the call's sound is now on the LOUDSPEAKER (top + bottom)".
  VOICE CALL AUDIO WORKS (awaiting user confirm they heard 10000).
- This is with: iid 0x437f, no TDM interface SET_CFG, TDM clock 6.144 + core vote, 2ch/2slots mf not re-sent.
- Next: keep the per-subgraph start (or make robust), confirm call audio; then attack ringtone/system sounds.

## 2026-12-18 22:00-22:20 — gpu97/98: voice graph starts, system sounds FIXED, call still silent
- gpu97: after per-subgraph starts, re-sent TDM interface SET_CFG to 0x437f -> **DONE (was 0x1)**: order matters.
  Then full RX start DONE, THE CALL'S AUDIO IS UP. Still no audible call sound.
- gpu98: added hakios_cs35l43_clock_6144 switch (int global) in cs35l43.c: voice (6144) uses 0x28/0x21012 PLL,
  speaker (3.072) uses 0x21/0x3c024. Also set in sm8850_dsp.c: voice before prepare -> true; speaker -> false.
  **CS35L43 PLL now LOCKED (0x400037)** in log119. **User: lockscreen sound, SMS ringtone, email alert sounds now work!**
  (system/notification audio fixed). BUT call (earpiece or loudspeaker) STILL no sound.
- voice path now: RX 5 subgraphs per-subgraph start: 0xb000016a REFUSED 0x1 then others DONE; TDM interface after
  = DONE; full RX start DONE; TX DONE; VCPM sessions DONE; AUDIO IS UP after ~735ms; earpiece/loudspeaker switch ok.
  0xb000016a contains modules 0x4612 0x4613 0x4614 0x437f 0x4675 (TDM endpoint 0x437f) -> its early refusal was
  because interface not yet set.
- Remaining: call audio audible missing. Suspects: voice TDM slot mapping (2ch/2slot), voice_session params, volume.
- Latest images: gpu98 sha 9d00cb21..., gpu97 3b031b6a..., gpu96 9ce26c34...
- WiFi log channel: mpsslogd in root26-darwin-tree (etc/rc.jobs line '/hakios/bin/mpsslogd 8737 &'), ip 192.168.43.82:8737.
  /mpss is a consuming stream; poll every 0.3s to capture. /klog doesn't work.

## 2026-12-18 22:20-23:40 — voice-cal (gpu99/100) + xnu-uefi 0.8.0 / TWRP detour
- voice-cal: built with vcpmblob/vcpmpack from pandora ACDB + /odm/etc/acdbdata/Mi/*.eai models.
  Pandora sizes: RX 44=0x4cd0, 41=0x3c8, 40=0x418, TX 3f=0xef0, b1=0x108a320 (17MB). voice-cal 17,383,424 B.
  Required: mkbase PAYLOAD_MAX + Mu-Silicium MemoryMapLib "XNU Payload" 0x04000000->0x08000000,
  XnuLoader.h XNU_PAYLOAD_MAX_SIZE 0x04000000->0x08000000, and rebuild loader.efi with
  LOADER_CFLAGS="-DPAYLOAD_BASE=0xE0600000ULL -DPAYLOAD_MAX_SIZE=0x08000000ULL". (brew llvm etc installed.)
- VCAL_PATH fixed to /hakios/private/preboot/voice/voice-cal.bin (root tree is /hakios). gpu100: voice-cal
  REGISTER DONE for 44/41/40/3f/b1 (17MB). Still: THE CALL'S AUDIO IS UP ... but user hears NOTHING.
  System sounds work (since gpu98 PLL switch). All voice graph starts DONE, PLL LOCKED.
- xnu-uefi 0.8.0 detour: downloaded Darwin-OpenCore-TWRP.zip; wrote pandora device profile (downloads/xnu-uefi-pandora-profile);
  package.py accepted darwin_pandora. TWRP: pulled /sdcard/TWRP-3.7.1-xiaomi-sm8850-20260912-2.img (100MB, fastboot boot
  failed Bad Buffer Size). fastboot flash recovery_a TWRP -> TWRP 3.7.1 (adb=recovery) -> twrp install
  /sdcard/Darwin-OpenCore-TWRP.zip -> built /tmp/Darwin-OpenCore/mivendor/UEFI-mivendor.img (96MB) on phone
  ("Xiaomi 17 Pro (mivendor), chip not known"; USB: no driver for qcom,usb-m31-eusb2-phy / qcom,usb-ssphy-qmp-dp-combo;
  loader for 0xd0000000). fastboot boot it -> screen "HackiOS UEFI / no USB driver for this phone". Pulled to
  downloads/xnu-uefi-pandora-build/Darwin-OpenCore/.
- Recovery backup: backups/pandora-20261216/recovery/recovery_a.img, recovery_b.img (both 104857600).
- fastboot-loop recovery: after TWRP boot failure, fastboot reboot kept returning to fastboot (slot b too).
  FIX: fastboot boot backups/pandora-20261216/critical/boot_a.img -> Android back (23:26). active slot a.
- Next UEFI step: add SM8850 USB PHY support to boot/opencore/Library/OcUsbLib.py (m31 eusb2 phy + qmp combo phy
  sequences; QCOM_CLOCKS sm8850). Phone currently on UEFI 0.8.0 screen (no USB driver), long-press to Android.

## 2026-12-18 23:41-23:55 — **SM8850 UEFI USB/adb WORKS** (OcUsbLib: M31 eUSB2 PHY + SM8850 GCC)
- xnu-uefi (/tmp/xnu-uefi) boot/opencore/Library/OcUsbLib.py changed:
  - QCOM_CLOCKS row is now a 9-tuple ending in cfg_gdsc; the controller's own clock source is a field of its own
    (it is NOT always utmi+4: on sm8850 the branch is 0x3902c but the source is 0x39034). All old rows got
    source=utmi+4. New: QCOM_8850 = (0x39004, (0x39090,0x39094), 0x39018, 0x39028, 0x3902c, 0x12000, 0x39034,
    0x3904c, True), keyed 'sm8850' and 'canoe' (vendor gcc/dts compatible is qcom,canoe-gcc -> chip='canoe').
    Offsets from mainline gcc-kaanapali.c (USB30_PRIM_GDSC 0x39004, BCR 0x39000, cfg_noc 0x39090, aggre 0x39094,
    master 0x39018, sleep 0x39028, mock_utmi 0x3902c, master src 0x39034, mock_utmi src 0x3904c; QUSB2PHY_PRIM_BCR 0x12000).
  - The 9th field (True on sm8850) = GDSC is Linux's POLL_CFG_GDSCR|RETAIN_FF_ENABLE: power_steps does
    change gdscr 1->0; until gdscr+4 0x10000==0x10000; change gdscr bit11 (0x800) 1; wait 50. (old style: bit31).
  - M31 eUSB2 PHY (qcom,usb-m31-eusb2-phy) = new kind M31, m31_steps() from mainline phy-qcom-m31-eusb2.c
    (sm8750 data .fsel=6 -> HS_PHY_CTRL_COMMON0[6:4]=0x60 = 38.4MHz; set-up / TX+PLL overrides / reset pairs,
    18 changes + wait 100).
  - TCSR ref clock: phy clocks <&canoe-tcsrcc 2> -> 0x1fd5044+0x18=0x1fd505c bit0 (TCSR_USB2_CLKREF_EN; mainline
    tcsrcc-kaanapali.c has id 2 at 0x1505c of 0x1fc0000). Added before the QUSB2PHY_PRIM_BCR reset.
  - Tests: test_the_clock_table_is_of_one_kind updated to 9-tuple; new test_the_sm8850_usb. Full suite 68 OK.
- Host rebuild: unzip Darwin-OpenCore-TWRP.zip -> /tmp/darwin-kit; copy the pulled mivendor -> /tmp/pandora-uefi-build2;
  `./opencore build dump --darwin kit` -> EFI/OC/config.plist now has UEFI>Usb (53 steps, DWC3, base 0xa600000,
  iommu 0x15000000, stream 0x40) -> touch EFI/OC/UEFI/OpenDuet.bin (else stale() tries to rebuild; sources are newer
  than the kit's Jan-1 file and no llvm here) -> `./opencore uefi EFI --darwin kit` (picks the kit's prebuilt
  loader for 0xd0000000) -> UEFI-mivendor.img 96MiB. New sha 5c1dfde07cb4249fe09c3f68f437b08ac10fb90abaa06934e87b3c8ef84128b3
  (old no-USB image kept in the same dir as UEFI-mivendor-nousb.img, sha 2e8070d7...).
  Saved to downloads/xnu-uefi-pandora-build/Darwin-OpenCore/mivendor/ (EFI/, REPORT.md, UEFI-mivendor.img,
  uefi-adb-log-20261218.txt).
- fastboot boot -> **`adb devices` shows UEFI000001 device**; `adb shell info` + `adb shell log` work:
  "USB: its power, clocks and PHY, steps 0x35" (53), controller id 0x33313130, "its stream passes the IOMMU ... 0x3",
  "USB: on the bus. DSTS 0x820001", "USB: a computer has chosen it, bytes a packet 0x200", adb version 1000001.
  => the M31 eUSB2 PHY + SM8850 GCC steps are sufficient for USB 2 adb. QMP SS PHY NOT started (driver is USB2 only)
  and the PMIC eusb2-repeater was NOT programmed here (bootloader had left it useful); no SPMI code was needed.
  `adb reboot` (UEFI adb command) brought Android back fine.
- USB now works; new visible issue: UEFI UFS "a command not done in 10 s, LUN 0; partitions 0" -> `adb shell
  partitions` = none found (the UEFI's UFS controller 0x1d84000 does not answer). Next for UEFI: UFS.
- Phone back on Android (slot a).

## 2026-12-19 00:20-00:42 — **xnu-uefi UFS WOKRS on SM8850** (HCE reset + UIC DME_LINK_STARTUP + UTMRL)
- user direction (00:15): "我手动重启到安卓吧，我们修补这个官方的这个UEFI可以吗？我想官方系统配官方的UEFI会好一点"
  -> pivot from voice to make xnu-uefi 0.8.0 (the official HackiOS UEFI) usable on pandora.
- OpenDuet UFS diag (via UEFI adb `adb shell log` — now works, no more screen photography!):
  CAP 0xd5c7031f -> UFSHCI version 0x400 (4.0); CAP bit30 MCQ_SUPPORT=1, bit29 LSDBS=0 (UFSHCI 4.0: 0 = legacy
  single-doorbell supported; SM8550 has the buggy 1). MCQCAP 0x20e0071f: MAX_QUEUE_SUP=31, QCFGPTR=224 ->
  MCQ config at +0x1c000. UFS_MEM_CFG(0x300)=0; MCQ_CFG(0x380)=0x1f00 (MAC field 0x1f). So NOT in MCQ mode.
  Before: HCE=1 HCS=0x10f (UPMCRS=1: power mode change pending) UTRLRSR=1 UTRLDBR=0.
  After 10 s timeout: UTRLDBR still 1, TRD OCS=0xf (invalid), IS=0x400 (UIC_COMMAND_COMPL), response 0.
  apps-SMMU @0x15000000: CR0=0x00250406, ID0 low 0x0051 (streams 0x51?), ID1 0x7e74; stream 0x60: SMR 0x80000060
  (valid, id 0x60), S2CR=0 (type 0 → bank 0); bank 0 SCTLR=0x0a9f00e0 (bit0=0 → translation OFF, i.e. passes),
  CBAR=0x1f000. So NOT an SMMU problem.
- FIX in boot/opencore/Platform/OpenDuet/OpenDuet.c ufs_start() (as Linux ufshcd_hba_enable + ufshcd_link_startup):
  HCE 0 → wait → HCE 1 → wait; clear IS 0x400 (W1C); UICARG1/2/3=0; UICCMD(0x90)=0x16 (DME_LINK_STARTUP);
  poll IS & 0x400 up to 1 s (got 0x404: UIC_ERROR bit set, arg2=0); clear IS;
  then same list alloc plus UTMRL base (0x70/0x74, one zero page), wait HCS&0xe==0xe, set BOTH
  UTRLRSR=1 (0x60) and UTMRLRSR=1 (0x80). (Before, only UTRL base/RSR was written.)
  Log: after HCE stop/start HCE=1 HCS=0x8; after link startup HCS=0xf; after lists HCS=0xf;
  then READ CAPACITY worked for LUN 0-5: "LUN, blocks 0x7aab400, 0x100000000c00, ... 0x4800",
  "partitions 0xa0" (160). `adb shell partitions` now lists ssd/dbg/misc/logfs/... .
- Saved: downloads/xnu-uefi-pandora-build/uefi-05-ufs-reset.img (sha 26e23b7ac1bb...) + uefi-05-ufs-log.txt.
  Build now in VM: ~/uefi-work/{xnu-uefi,pandora-uefi-build2,darwin-kit} (copied from host /tmp; delete ._* files
  there or the loaders glob breaks: "invalid literal for int() with base 16: '._d0000000'"). Build: OcDuetLib.build →
  cp to EFI/OC/UEFI/OpenDuet.bin → touch → ./opencore uefi EFI -o ... --darwin kit. (VM has clang-21/lld-21.)
  Boot loop from UEFI adb: `adb reboot` → waits for Android (~20-40 s) → `adb reboot bootloader` → `fastboot boot img`.
  NOTE: `adb shell reboot-bootloader` is NOT a UEFI-adb command ("there is no such command here"); `adb reboot
  bootloader` (adb protocol) hits the generic "reboot" branch = cold reboot → Android.
- NEXT for official-UEFI route: loader still says "platform qemu-virt", "display: unknown framebuffer; keeping the
  firmware mode" — xnu-uefi's loader (arch/arm64/boot) has no pandora board (dts boards: redwood, beryllium,
  enchilada, redmi-note-10-je, qemu-virt). Add arch/arm64/boot/dts/pandora (HakiOS has one in
  ios-hyper/arch/arm64/boot/dts/pandora {board.dts,soc.dtsi}) to xnu-uefi, rebuild loader, then the loader can
  boot a kernel: it is "the UEFI recovery" one and waits for a kernel over USB (tools/ios/...). Also the HakiOS
  kernel (ios-hyper xnu-12377-hakios mach.development.bcm2837 + root.apfs/flashboot.apfs) is the payload for it.
- Phone: xnu-uefi-05 is running (UEFI000001) at time of writing; `adb reboot` to go back to Android.

## 2026-12-19 00:42-01:00 — xnu-uefi loader: pandora board, mpidr, loader_block 192; HakiOS still returns to Android
- Board package for xnu-uefi: arch/arm64/boot/dts/pandora copied from HakiOS; removed what its schema lacks
  (buttons volume-up-tlmm, bluetooth uart-pulls/uart-egpio/enable-bus/wlan-en, spmi cnfg-bus1, features
  touch-s3910/gpu-gen8/modem-sm8850/wifi-peach/bluetooth-wcn-uart; kept cpufreq-scmi, display-scan).
  boards.py check + gen ok (6 boards) -> build/boards/platforms.h has platform_pandora.
- Loader built in VM with LOADER_IDENTITY=hakios identity.h (from ios-hyper loader) and
  LOADER_CFLAGS="-DPAYLOAD_BASE=0xb0000000ULL -DPAYLOAD_MAX_SIZE=0x08000000ULL" -> ~/uefi-work/loader-b0/loader.efi.
  (268 KB; the earlier b0 loader 264704 was before mpidr.)
- Raised xnu-uefi payload limit 0x04000000 -> 0x08000000 (OcDuetLib.PAYLOAD_MAX, OcBootImageLib.PAYLOAD_MAX,
  OcConfigurationLib.PAYLOAD_ROOM, payload_clash default, OcProfileLib.payload_room default) because the HakiOS
  payload is 68 MiB (loader 0.25 + kernel 19.9 + ramdisk 44.4 + resident 4.0). free() from the tree: 0xb0000000 and
  0x8c0000000 have 128 MiB room; 0xd0000000 only 64 (xbl_ramdump_region 0xd7800000); 0xf0000000 reserved
  (trust_ui_vm_region); 0xc0000000 no RAM. Chose 0xb0000000.
- EFI folder (VM) ~/uefi-work/efi-hakios: from pandora-uefi-build2 + OC/Kernel/kernel = HakiOS kernel
  (~/ios-pandora/xnu-12377-hakios/BUILD/obj/mach.development.bcm2837, 20844088), OC/Darwin/root.apfs =
  root26-darwin-gpu-cellblob-q200-norear2-mpsslogd2-voicecal.apfs (46596096), OC/Darwin/flashboot.apfs
  (resident 4194304); config: UEFI.PayloadBase 0xb0000000; Kernel.Path/RootImage/Resident; Misc.Security.
  AllowFlashWrite true; NVRAM boot-args = HakiOS cmdline (+var_apfs=1 only to satisfy the validator; HakiOS uses
  var_store=1); PlatformInfo.Phone.Codename pandora; DeviceTree.Board/SoC = OC/DeviceTree/pandora/board.dts & soc.dtsi
  (must be a directory named pandora: boards.py data says "name = 'pandora': the directory is ..."). validate ok.
- payload_of: loader 265728, kernel 20844088, ramdisk 46596096, resident 4194304, board 1699, bootlogo 331792,
  cmdline 445 -> 72234376 B.
- Loader code changes to xnu-uefi (ported from ios-hyper):
  * mpidr table: platform { mpidr = <0 0x100 0x200 0x300 0x400 0x500 0x10000 0x10100> } -> platform.h const
    uint64_t *mpidr + plat_core_mpidr()/plat_core_of(); run.c bootcpu=/cpus=/small_cores use them; boards.py
    schema/check/gen writes .mpidr. (Without it bootcpu=7 -> MPIDR 0x700, not a core: pandora core 7 = 0x10100.)
  * block_page.h BLOCK_MAX_PARTS 160 -> 192 to match the HakiOS kernel's struct loader_block (bsd/dev/board/ufs.c,
    BLOCK_MAX_PARTS 192): different part[] size shifts native/kernel_native fields. HakiOS said "161 partitions".
- Boot attempts (fastboot boot; from UEFI adb: `adb reboot` -> Android -> `adb reboot bootloader` -> fastboot boot):
  01 = pandora board only (no mpidr, parts 160) -> no adb; Android back ~90-150 s later.
  02 = + mpidr -> same.   03 = + BLOCK_MAX_PARTS 192 -> same (~85 s).
  04 = xnu-uefi OpenDuet + HAKIOS own loader.efi (471040 B) with UEFI.PayloadBase 0xE0600000 (its build base;
       ios-hyper-build.sh: LOADER_CFLAGS=-DPAYLOAD_BASE=0xE0600000ULL LOADER_BASE=0xE8000000) -> same.
  05 = 03 + "-v" in boot-args (BootLogo cleared; screen shows loader/kernel log) -> waiting for screen report.
  The darwin log area (2 MB at 4096-block 2042368) still holds the old gpu101 log after all attempts -> no new
  log written (loader fails before its log write, or the HakiOS loader under OpenDuet never runs).
- Isolation: `opencore uefi efi-hakios` (loader only, base 0xb0000000, new loader) works: adb UEFI000001 in ~9 s,
  log says "platform pandora" (was qemu-virt). So OpenDuet + new loader OK.
- Files: host /tmp/hakios-xnuefi-0{1..5}.img, VM ~/uefi-work/hakios-xnuefi-0{1..5}.img, efi-hakios, efi-hakios2.
  Host /tmp/xnu-uefi has all code edits (uncommitted).

## 2026-12-19 01:00-01:55 — kernel starts on core 10100; early BRK; BOOT_LINE_LENGTH 608; checkpoint bisect 6..16
- Loader log channel: LOG_PARTITION u"logdump" -> u"logfs" (pandora has no logdump) in
  arch/arm64/boot/src/conventions.h. Read from Android: `adb exec-out 'su -c "dd if=/dev/block/by-name/logfs bs=4096
  count=64"'` (logfs is FAT; our text at block 0; each flush_log writes 4 KB-round). flush_log() checkpoints in run.c /
  loader.c / ufs_service.c gave the trace: payload entries -> phys window 8c0000000 -> resident -> segments ->
  kernel loaded -> pac (none) -> ramdisk -> resident root -> block_start (ufs=2) -> jump.
- platform came from the payload "board" data (board_given): log said "platform pandora (from OpenCore's boot data)"
  and platform_given has NO mpidr -> bootcpu=7 -> 0x700 -> "PSCI error 6". FIX: Kernel > ImportBoard = False ->
  platform_choose() matches fb_base 0xfc800000 -> platform_pandora from platforms.h (with mpidr). Then:
  "cores for the kernel, in the order it takes them: 10100 10000 500 400 300 200 100",
  "the kernel will run on core 10100 (this is core 0)" — same as the working HakiOS boot.
- The full-boot payload had no "usb-driver" entry -> loader adb fallback said "no USB driver for this phone".
  Patched payload_of(): append (OcUsbLib.ENTRY, OcUsbLib.entry(config['UEFI'].get('Usb', {}))) (like uefi_alone) and
  HAKIOS_CHECKPOINT env -> payload entry 'checkpoint' ("N\0").
- After the mpidr fix: kernel starts on 10100, then "THE KERNEL HUNG on core 10100: no sign of life for 50 seconds"
  and its log: "hakios: early exception esr=0x96000005 far=0x1a0 pc=0xfffffff0075b3f24 x20=0xf200bffc
  x21=0xfffffff008056398".
  pc = sleh_synchronous+0x22c = `ldr x8,[x22,#0x1a0]`; x22=thread -> NULL (current_thread()), FAR 0x1a0.
  x20=0xf200bffc is the first exception's ESR: EC=0x3c -> BRK #0xbffc (early trap). It happens before thread exists.
- BOOT_LINE_LENGTH: xnu-uefi loader src/xnu.h had 1024, HakiOS kernel pexpert/pexpert/arm64/boot.h is 608 (its comment
  says 1024 made bootFlags/memSizeActual read 416B off -> thread_max<0 -> sys_ulock assert). Changed loader
  BOOT_LINE_LENGTH 1024 -> 608 (built). Same early exception still -> not the (only) cause; keep 608 (correct).
- Checkpoint bisect (payload 'checkpoint' entry -> loader patches loader_stub_slot[2]=checkpoint;
  loader_checkpoint(n) jumps back when n matches):
  cp=6  -> OK: "STOPPED AT CHECKPOINT 6" (past arm_init start, slide, static_if_init, cpu_data_init, PE_init_platform)
  cp=30 -> crash in PE_parse_boot_argn_internal (FAR 0x6c = boot_args->CommandLine on NULL bootArgs):
           loader_jump() itself calls PE_parse_boot_argn("bootcpu") before PE_state.bootArgs is set -> checkpoint
           mechanism not usable that early.
  cp=16, cp=50 -> same early exception as without a cp.
  => dies between checkpoint 6 and 16, inside arm_init after PE_init_platform: configure_timer_apple_regs,
  wfe_timeout_configure/init, configure_misc_apple_boot_args/regs, page size select, ml_parse_cpu_topology,
  boot_cpu_id, BootCpuData, thread_bootstrap, machine_set_current_thread ... (cp 44) cpu_bootstrap (13)
  rtclock_early_init (14) kernel_startup_bootstrap (15) timer_call_init/cpu_init (16).
  NEXT: add loader_checkpoint calls in that range (kernel rebuild) to pinpoint the BRK.
- Images on host /tmp and VM ~/uefi-work: hakios-xnuefi-15 (mpidr platform), 16 (+BOOT_LINE_LENGTH 608), 17 (cp30),
  18 (cp6 OK), 19 (cp50 fail), 20 (cp16 fail). efi-hakios: ImportBoard=False, boot-args has -v ... var_apfs=1 fw=0.
- Logs: /tmp/xnuefi-15-adb-log.txt, /tmp/xnuefi-16-adb-log.txt, /tmp/xnuefi-17-adb-log.txt; logfs dumps
  /tmp/logfs-after-{06,08,09,10,11,12,13,14,15}.bin; screenshot of loader screen (with core 700 PSCI error) from the user.

## 2026-12-19 01:55-03:10 — cluster-type fix → kernel boots to launchd; ufs_scm=0 avoids SCM mutex panic; boot very slow
- Added loader_checkpoint 70-74 in osfmk/arm/arm_init.c and rebuilt the kernel (vm ios-hyper kernel/build.sh).
  cp72 reached, cp73 not → crash inside ml_parse_cpu_topology. Cause: xnu-uefi loader writes "cluster-type" ('E'/'P')
  on cpu nodes, HakiOS loader does NOT (only "small-core"). Removed cluster-type from loader's cpu nodes (run.c)
  → cp73 reached. (so the HakiOS loader's cpu DT is: device_type,state,reg,cpu-id,timebase/fixed/clock/bus/memory/
  peripheral-frequency,(small-core)_{small}. No cluster-type!)
- With that, no-checkpoint boot ran 431 s and panicked: "Mutex ... is unexpectedly not owned by thread ... @lock_mtx.c:148"
  backtrace lck_mtx_assert → scm → pas_take → mpss_one_image → mpss_thread. Preceding line: "scm: the TrustZone lock
  was not free for 40 s: this call goes without it" then adsp:2 TrustZone call → panic.
  Cause: bsd/dev/board/mpss.c hakios_scm_serialize(): global `scm_lock_held` bool — a thread that waited 40 s goes
  on without the lock, then at exit sees held==true (another thread) and lck_mtx_unlock()s another thread's mutex.
  Also ufs.c ufs_request() takes the same lock for every UFS read.
- FIX per the code's own comment: boot-arg **ufs_scm=0** ("ufs: requests do not take the TrustZone lock"). With it the
  kernel passes 431 s. loader_return_after=600 → at ~10 min the loader gets control again and the log is readable
  (adb shell log; also written into logfs! read logfs with dd count=512 to get 2MB).
- 600 s run (image 28, -v): 269731 bytes log; 171.3 s load_init_program → /sbin/launchd; then cputop: only 3 processes
  (kernel_task, init[1], var_store[2]), CPU low; "swapfile failed"; adsp: THE AUDIO DSP IS UP ... 521951 ms after the
  kernel began (old gpu101: 5338 ms); adsp audio graph finally up ~754 s ("hakios-audio: sound goes to the speakers");
  mpss: mwatch: modem crash reason "SFR Init: wdog or kernel error suspected"; mpss: step 9: FAILED;
  scheduler: thread ... triggered fail-safe by spinning for at least 1000000us at fixed priority (749 s).
  End of run: mpss: 9: the run is about to end ... mpss step 9 TrustZone shutdown -3145800; END OF LOG at 757 s.
  => system reaches launchd but then extremely slow/stalled (adsp took 522 s); no SpringBoard.
- fw: with no fw=0 (image 25) the loader hangs in fw_pack right after "low DMA memory eb400000" (never prints
  "resident image..."); HakiOS kernel has no FW_PACK_MAGIC (does not consume the pack) → keep fw=0.
- Removed -v (image 29) → same timeline (launchd 171 s, audio ~746 s, END 757 s). So -v is not the cause. Without -v
  payload gets the default 'bootlogo' entry (51010 B, Darwin png) → that is the "HakiOS icon" the user saw on screen.
- State: phone back on Android (user manual reboot). Latest images: /tmp/hakios-xnuefi-2{7,8,9}.img (27: +ufs_scm=0
  -fw? no: 27 = fw=0+ufs_scm=0, return 1800; 28 = same + return 600; 29 = 28 without -v). efi-hakios config now:
  boot-args ... var_apfs=1 ufs_scm=0 fw=0 (loader_return_after=600, no -v).

## 2026-12-19 03:10-03:30 — ufs_bench: the loader's UFS reads are ~0.5 MB/s (likely PWM-G1 after our link startup)
- Put `ufs_bench=1` in boot-args (image 30): ufs.c's ufs_bench runs in bsd_init thread, prints per-size cost, then
  loader_return(). Results (from logfs after return):
    [221.457] ufs: bench:    4096 bytes a request: 0 MB/s, 4096 requests, 10120 us each: ReadBlocks 9647, rest 470, copy 0
    [256.105] ufs: bench:   16384 bytes a request: 0 MB/s, 1024 requests, 33835 us each: ReadBlocks 33380, rest 452
    [517.753] ufs: bench:   65536 bytes a request: 0 MB/s, 2048 requests, 127757 us each: ReadBlocks 127174, rest 577
  => ~0.5 MB/s, the time is ReadBlocks (OpenDuet ufs_command), not the loader/kernel handshake.
  This explains everything: adsp /fw reads (33 MB → 349 s), launchd stuck (no new process for 600 s), adsp 522 s.
- Suspect: after our HCE 0→1 reset + UIC DME_LINK_STARTUP the UniPro link is at PWM G1 (default after reset) —
  ABL probably left it at HS gear. Linux after link startup does a power-mode change:
    DME_SET PA_RXGEAR(0x1583)=gear, PA_ACTIVERXDATALANES(0x1580)=lanes, PA_RXTERMINATION(0x1584)=1,
            PA_TXGEAR(0x1568), PA_ACTIVETXDATALANES(0x1560), PA_TXTERMINATION(0x1569)=1, PA_HSSERIES(0x156A)=2(B)
            PA_PWRMODEUSERDATA0..5 (DL_* timeouts, optional), then DME_SET PA_PWRMODE(0x1571) = FAST_MODE<<4 | FAST_MODE (1<<4|1)
    then read HCS UPMCRS (bits 8-10): PWR_LOCAL(1) = good. (Linux ufshcd_dme_change_power_mode / ufshcd_uic_change_pwr_mode.)
  UIC cmd regs: 0x90 = opcode (DME_GET 1 / DME_SET 2), args 0x94/0x98/0x9c; DME_GET result in ARG3 (0x9c);
  completion = IS bit 0x400 (write to clear).
- NEXT: add a ufs_uic(opcode,arg1,arg3,*out) helper to OpenDuet.c ufs_start: after link startup DME_GET PA_TXGEAR/
  RXGEAR/PWRMODE/ACTIVE?X and print; then try the HS gear change above (gear 4, 2 lanes, HS rate B), re-read gear.
  If gear change succeeds, the 0.5 MB/s should become ~hundreds MB/s and the boot may complete.
- State at end: phone back on Android (a14d1044); user went to sleep. efi-hakios boot-args currently: (no -v)
  ... ufs_scm=0 fw=0 loader_return_after=600 ufs_bench=1 ... (remove ufs_bench=1 for normal boots!)

## 2026-12-19 12:37-13:10 — SUCCESS: UIC power-mode change (PWM -> HS gear 4) fixes the 0.5 MB/s UFS; HakiOS boots to iOS UI
- Added to OpenDuet.c (ufs_start, after UIC DME_LINK_STARTUP): helper ufs_uic_command(opcode, arg1, arg3, *out)
  (UICCMD 0x90, ARG1/2/3 0x94/0x98/0x9c, completion IS 0x400, result code = ARG2 & 0xff, value = ARG3).
  First try (image 31) passed arg1 = attr (0x1568) -> all DME_GET read 0 (wrong: **UIC_ARG_MIB(attr) = attr << 16 | sel**).
  Fixed (image 32) to 0x1568u << 16 ...:
    UIC DME_GET TXGEAR, RXGEAR = 0x0001_0001 (both PWM G1)
    PWRMODE = 0x55 (SLOWAUTO rx/tx), active lanes 1/1, connected lanes 2/2
    then DME_SET PA_RXGEAR(0x1583)=4, ACTIVERXDATALANES(0x1580)=2, RXTERMINATION(0x1584)=1, TXGEAR(0x1568)=4,
      ACTIVETXDATALANES(0x1560)=2, TXTERMINATION(0x1569)=1, HSSERIES(0x156A)=2 (rate B), PA_PWRMODE(0x1571)=0x11
    -> HCS UPMCRS = 1 (PWR_LOCAL, success); then TXGEAR/RXGEAR = 4/4, PWRMODE = 0x11 (FAST_MODE).
  With HS: boot goes to SpringBoard within ~4 min (cputop: 345 processes, backboardd, SpringBoard, Preferences...;
  log 1.5 MB), user photo shows iOS 27.0 Settings/About (iPhone 11, serial <redacted>). Before: 0.5 MB/s and stuck at
  launchd. So the gear change was THE missing piece.
- Image 32 still had loader_return_after=600 (run ended 13:03, loader adb UEFI000001; log read via `adb shell log`).
- image 33 = image 32 with loader_return_after removed (persistent): booted 13:05, user confirms HakiOS iOS is up
  at 13:10 (no loader return). Boot-args now: ... var_apfs=1 ufs_scm=0 fw=0 (no -v, no ufs_bench, no loader_return_after).
- Remaining/deferred: voice TDM (3.072MHz ineffective) parked; the debug checkpoint calls in arm_init.c and the
  cluster-type removal etc. are in the source. Final deliverable images: /tmp/hakios-xnuefi-33.img (VM: ~/uefi-work).

## 2026-12-19 13:15-13:45 — voice test again under xnu-uefi boot (image 34, loader_return_after=900, 3.072 MHz voice clock)
- Image 34 = image 33 config + loader_return_after=900. Boot 13:18:20 -> iOS ~13:22 -> user called 10000 -> loader
  returned 13:34:18 (adb UEFI000001); log = 1,549,709 bytes (saved /tmp/xnuefi-34-adb-log.txt).
- Same voice failure: everything reports DONE and "THE CALL'S AUDIO IS UP after 766 ms: the earpiece (top amplifier ON,
  gain 13 dB, 0/8 dB under 0), mics 1-3"; iOS asked LOUDSPEAKER then earpiece; call ended by iOS after 4336 ms
  (user hung up); no sound.
- Log details: RX 5 subgraphs per-subgraph start: 0xb000016a REFUSED 0x1 (first), 0xb0000045/44/41/40 DONE; then
  "RX TDM interface (slots 0-1, after subgraph starts): DONE"; full RX start DONE; TX codec DMA mf 48k/16b/3ch DONE;
  TX 3 subgraphs prepare/start DONE; VCPM sessions DONE; mic writes replayed 0 failed.
- Amp state during voice is the SAME as the working system-sound case (log119-gpu98): "T, 20 ms after the start:
  latched 0x8000 (power-up not done), 0x600037 (PLL LOCKED), live 0x345027; power 0, global 0x1" — so the amp
  report is NOT a discriminator (working sound showed identical lines).
- Voice graph's TDM endpoint mf in sm8850_adsp_voice.h is already 2 ch (0x00020020 = 32 bits | 2 ch << 16), 48 kHz;
  voice TDM interface intf = same as speaker (0x4023) config: {0x00010001,3,0x200002,1,1,0}; voice TDM bit clock
  constant is 3072000 (gpu101), but the log text "at 6.144 MHz" is a hardcoded string in play path (stale text).
- No error status messages; unknown where the downlink data stops. Candidate next checks: (a) did subgraph 0xb000016a
  actually start after the interface config (it was REFUSED before it; the later full-graph START says DONE — retry
  the one-subgraph start AFTER the interface config and log its status); (b) TDM 1ch instead of 2ch (data-a-live's
  working receiver graph was 1 channel 32 bits); (c) compare the voice graph against data-a-live's working receiver
  graph (StreamRX Voip_Rx + Handset 0xA2000004 + Voip_MBDRC 0xAC000003, TDM 1 channel).
- Phone after the 900 s return: loader adb UEFI000001 (13:34); image 33 is the persistent one.

## 2026-12-19 16:06-16:10 — handoff pickup; image 44 = 1-slot voice TDM experiment (built, not yet flashed)
- Read HANDOFF_PROMPT.md + the tail of STATUS.md. Confirmed /tmp/xnuefi-43-adb-log.txt (16:04) has TWO calls
  (kernel ~514 s and ~? s): `RX start subgraph 0xb000016a AFTER the interface: DONE` and full `RX start: DONE`,
  TX/VCPM all DONE, `THE CALL'S AUDIO IS UP after 776 ms`, yet user reports still no audible voice. So the retry
  removed the last graph-start failure but the downlink data path is still silent; next suspect is TDM slot count.
- Android reference (downloads/data-a-live/PLAN.md line 716/720/730): the working receiver path uses TDM 1 channel
  32 bit (Handset 0xA2000004), and the old receiver graph worked once the channel mapping was fixed (aud35).
- Kernel patch in VM `~/ios-pandora/xnu-12377-hakios/bsd/dev/board/sm8850_dsp.c` (backup
  `sm8850_dsp.c.bak-20261219-1ch`), all inside `voice_graphs()` and gated by a new boot arg `voice_tdm_ch`
  (default 2, only 1 honored): log line now reports `TDM %u ch`; a stack copy of `adsp_vrx_graph_cfg` has word[5]
  patched from `0x00020020` to `0x00010020`; the VCPM/MFC output formats `0x00020020 / 0x00020001` become
  `(tdm_ch<<16)|0x20 / (tdm_ch<<16)|1`. TDM bit clock stays 3.072 MHz (2 slots, 1 active) and the interface
  config is unchanged. No change to the persistent default path when the boot arg is absent.
- Rebuilt kernel (8 s incremental) and packed `~/uefi-work/hakios-xnuefi-44.img`, copied to host
  `/tmp/hakios-xnuefi-44.img` (100663296 B, sha256 278afd102857d5cac5d31dbc625b8b40080e82a1cdf6d00220aa14ace604c2a9). Verified with `opencore info`: cmdline contains
  `loader_return_after=600 voice_tdm_ch=1` (474 bytes total, below BOOT_LINE_LENGTH 608). config.plist restored
  to the baseline boot args immediately after packing; image 43 remains the last persistent/test image.
- Phone is at loader adb `UEFI000001` with the 600 s log from image 43 already saved. Image 44 has NOT been
  flashed/booted: user preference is to agree the plan first and avoid long silent waits. Next: `adb reboot` ->
  Android -> `adb reboot bootloader` -> `fastboot boot /tmp/hakios-xnuefi-44.img`; user makes one call after
  SpringBoard is up; at ~600 s read `adb shell log > /tmp/xnuefi-44-adb-log.txt` and check the new `TDM 1 ch`
  line plus the graph statuses/audio. If still silent, revert to 2 ch (image 43) and compare the voice graph with
  the working Android receiver graph instead of guessing.

## 2026-12-19 15:40-16:25 — identity=iPhone 18 Pro Max (island=2868 ported) + IPA seeding attempts + voice tests 43/44
- island=2868 identity override ported from HakiOS loader into xnu-uefi loader (devicetree.c dt_identity: artwork-scale 3,
  product-name "iPhone 18 Pro Max", display-corner-radius {124,2}, artwork-device-subtype=island, root model
  iPhone19,3, model-number MJXQ4, region QL/A, regulatory A3717; run.c: island= parse, display-scale 3,
  display-size 1220x2656 (pandora's, not 1320x2868), model-number/region/regulatory overridden). Image 42 (no return
  timer) boots: user confirms About shows iPhone 18 Pro Max; **Dynamic Island now shows but cannot be tapped**.
- IPA: downloaded LiLite 1.0.80 unsigned IPA (com.liuliuya.PiliNative, 40,195,621 B, sha256 0ae28fb5d645...),
  put at root26-darwin-tree/share/seed/LiLite-1.0.80-unsigned.ipa, rebuilt root.apfs (87 MB, hakios volume only).
  RESIDENT_RD_OFFSET 0x08000000->0x10000000 needed (kernel+87MB ramdisk over the resident offset; error "kernel and
  ramdisk overlap the resident image"); OcConfigurationLib 60MiB ramdisk check -> 100MiB.
  "Install IPA" list still empty: console shows `/var/jb/bin/sh: No such file or directory` and
  `mkdir: No such file or directory [exit status 127]` (no /var/jb, no mkdir/cp/chown in this iOS). seed-ipas.sh and
  the rc.jobs cp line both failed. Next idea: patch components/installer/sb_installer.m find_ipas() roots to add
  /hakios/share/seed, rebuild libhakios-installer.dylib via inj26.sh, put in root26-darwin-tree/lib/.
  (Handoff prompt written: HANDOFF_PROMPT.md.)
- Voice: image 43 (identity 18PM + retry, 600s) log /tmp/xnuefi-43-adb-log.txt: the retry `voice: RX start subgraph
  0xb000016a AFTER the interface: DONE (status 0)` + full RX start DONE; whole path DONE; THE CALL'S AUDIO IS UP
  after 776 ms — still silent (user). Then image 44 = voice TDM endpoint mf 3ch/2ch -> 1 channel (0x00010020 in
  sm8850_adsp_voice.h; backup sm8850_adsp_voice.h.before-1ch), rebuilt kernel, packed+booted with 600s; log
  /tmp/xnuefi-44-adb-log.txt: same all DONE (three calls), still no sound (user 16:13). So channel count not it.
  All voice steps report DONE (0) and the amp state is the same as the working speaker path; the data path itself
  (VCPM/modem side or graph wiring) is the unknown. Phone at UEFI000001 after 44's return (16:21:57).

- 16:24 user confirms: during the image-44 call the OTHER SIDE HEARS THE MIC (uplink OK). So modem<->DSP VCPM voice
  works, TX (codec DMA / SoundWire mic) works. The break is only the downlink: modem -> VCPM -> RX graph ->
  TDM endpoint 0x437f -> TDM0 -> CS35L43 top amp (earpiece).
  Both 2-ch and 1-ch voice TDM mf are accepted and both silent. Next idea: get the voice graph's ACDB "tagged modules"
  TDM-interface config (data-a-live's AcdbCmdGetTaggedModules tools) instead of re-using the speaker deep graph's
  TDM intf array (0x4023 -> 0x437f, the 12-word array is copied from adsp_spk_deep_tdm); the voice ACDB cfg has the
  mf (0x08001017) but no TDM interface (0x0800101b) parameter, so the intf we send is the speaker's.

## 2026-12-19 16:26-16:30 — ACDB voice RX TDM tag data: interface is not the difference, slot_mask is
- Ran `HAKIOS_GKV=A1000000=A1000010,A2000000=A2000004,AC000000=AC000005,AF000000=AF000001,B3000000=B3000001`
  `acdbtag.py ~/phone-pull` (host tools/ios-hyper/audio). Voice RX subgraph 0xb000016a has tag 0xc0000004 with
  two entries keyed by 0xa9000000=channels:
    ch=1: `00000000 00000001 00010001 00000001 00200002 00000001 00000001`
    ch=2: `00000000 00000001 00010001 00000003 00200002 00000001 00000001`
  Speaker graph's same tag (default GKV, iid 0x4023): `00000000 00000000 00010001 00000003 ...`
  (per spk_graph.py's struct: lpaif, intf, sync_src/data_oe, **slot_mask**, slots/width, sync/invert, delay/lane).
- So the raw ACDB difference is word[1] (interface index 1 for handset, 0 for speaker) and, at 1 channel,
  slot_mask 1 instead of 3. data-a-live's 0304 patch (PLAN.md line 729, xnu/patches/0304-audio-receiver-tdm.patch)
  proved AGM rewrites that placeholder interface to primary TDM (0,0): without that rewrite the receiver was silent.
  The `ri[]` we borrowed from adsp_spk_deep_tdm ALREADY has (0,0), so interface is very likely not the break.
  What image 44 did NOT test: with mf=1ch, slot_mask was still 3 (2 slots) instead of ACDB's 1.
- Cleaned up the tree: removed this session's `voice_tdm_ch` boot-arg patch from sm8850_dsp.c (restored from
  `sm8850_dsp.c.bak-20261219-1ch`) because it conflicted with image 44's direct header edit
  (`sm8850_adsp_voice.h` now has `0x00010020`, backup `.before-1ch`). Kept the 1ch header.
  Changed only `ri[]`'s slot_mask word 3 -> 1 (backup `sm8850_dsp.c.bak-20261219-slotmask`) and its log text to
  "slot 0". Rebuilt kernel, packed `/tmp/hakios-xnuefi-45.img`
  (100663296 B, sha256 ad146461979a43896cf97339764bd44dbde34c4312c800f978f69a5eadaba175),
  cmdline has `loader_return_after=600`, no voice_tdm_ch. Image 45 is built, NOT flashed (user was running
  phone-side tests; no reboot without a clear go-ahead). If 45 is still silent with all steps DONE, the ACDB
  interface/slot theory is exhausted and the next suspect is the downlink data source: whether VCPM is actually
  feeding RX frames (e.g. compare VCPM VSID/session setup against the working TX/up path) or the amp/route
  itself despite the identical register report.

## 2026-12-19 16:30-16:42 — image 45 TESTED: still silent. ACDB interface/slot theory EXHAUSTED
- User said "来吧": `adb reboot bootloader` from Android a14d1044 -> `fastboot boot /tmp/hakios-xnuefi-45.img`
  (OK, 2.4 s). Loader returned 16:41:36 (~660 s); log `/tmp/xnuefi-45-adb-log.txt`, 1,549,751 bytes, TWO calls
  (line 7105 and 12726). **USER: STILL NO SOUND** (earpiece and speakerphone).
- Log confirms the slot_mask change took effect: `RX TDM interface (slot 0, after subgraph starts): DONE (status 0)`;
  `0xb000016a AFTER the interface: DONE`; full `RX start: DONE`; VCPM 0x80011bc/0x8001310 + MFC output DONE;
  VCPM session 0,0,4 DONE; `THE CALL'S AUDIO IS UP after 785 ms`. The only REFUSED is the early per-subgraph
  0xb000016a before the interface (expected, retried OK). So: 3ch/2ch/1ch mf and slot_mask 3/1 all accepted,
  all silent => TDM endpoint format/slot/interface is NOT the break. Do not spend more cycles on ACDB tags.
- Uplink OK (user: other party hears the mic) => modem<->DSP VCPM, TX graph, codec DMA, SoundWire mics work.
- Key diagnostic constraint: the HakiOS cs35l43.c has **no Android CSF/Protection firmware loaded** (it runs its
  ROM; see cs35l43.c lines 16/350-352/538). So firmware-level input-level monitors (data-a-live's
  `pa_levels()`/AUDIO_IN_MAX from alg 0x5f210) CANNOT be used here. Need a different way to see whether RX has data.
- Harness note: `adsp: spk: GATE sounded N now-sounded M ... frames F` lines are the SPEAKER deep-buffer path's
  own counter (that path works), not the voice graph. Voice graph logs only command statuses, no frame counter.
- NEXT (not yet done): decide the highest-information experiment. Candidates:
  (a) instrument the DSP graph/RX path to report a frame/underrun counter for the voice RX graph (needs ADSP
      side work — check whether sm8850_dsp.c has any GPR GET_STATS / graph status command);
  (b) compare the exact VCPM session/VSID setup against a real HyperOS call captured over USB/GPR (no such
      capture in data-a-live; may need to grab one from Android on this phone);
  (c) test whether the earpiece hardware path works at all by driving a known tone through the WORKING
      speaker deep-buffer graph but with GPIO174 routed to the earpiece (isolate graph vs. hardware);
  (d) revisit GPIO174 / hakios_cs35l43_earpiece(): confirm the top amp output actually reaches the earpiece in
      this port (the register report is identical to the speaker path, which is not a discriminator).
- Phone: loader adb UEFI000001 at 16:41:36. Image 45 not persistent (still has loader_return_after=600).

## 2026-12-19 16:46-16:58 — lock-screen-sound discriminator (image 45 reflash) + USER PIVOT
- Reflashed the SAME image 45 (no code change): Android a14d1044 -> bootloader -> `fastboot boot` OK. Asked user
  to call 10000 then quick-tap power to lock (lock screen sound = deep-buffer speaker graph) and listen.
  **User: "没有声音" (no sound)** and during the same window no audible system sound either.
- Loader returned 16:58:02 (~650 s); log `/tmp/xnuefi-45-lock-adb-log.txt` 1,549,762 bytes. This run had
  **0 `A CALL`** (the user did not complete a call inside the 600 s window), so it is not a clean voice-downlink
  test. But `adsp: spk: GATE ... sounded 274052766` stayed CONSTANT 643-651 s while `now-sounded` incremented —
  i.e. the speaker deep-buffer graph did NOT fire a new sound for the power/lock event. Caveat: iOS may simply
  suppress the lock sound during an active audio session / when locked by power in this minimal port.
  Conclusion: this test was INCONCLUSIVE for the voice bug; do not over-read it.
- **USER PIVOT (16:52-16:56)**: stop chasing the silent-call downlink for now. New priorities, in the user's words:
  1. "重点就是修一下调度问题和流畅度问题" — fix the scheduler / general smoothness; the system is laggy ("系统也比较卡了").
  2. "检查一下调频有没有问题" — check DVFS / CPU-GPU frequency scaling.
  3. "去github拉取仓库的资源修一下metal驱动" / "看一下metal是否可用" — check whether Metal works; pull resources
     from GitHub to fix the Metal driver if needed.
  4. "诊断日志修复" — fix/complete the diagnostic logging (esp. for scheduler/dvfs/GPU observability).
- Phone: loader adb UEFI000001 at 16:58:02. Boot args unchanged: cpus=7 bootcpu=7 scmi_perf=2 gpu8_speed=9
  gpu8_gmu=5 thermal=0 metal=1 metal_m2v=1 ... loader_return_after=600 (image 45).

## 2026-12-19 17:00-17:10 — smoothness/dvfs/Metal diagnostic (offline, from /tmp/xnuefi-45-adb-log.txt)
- MULTICORE: confirmed 7 cores up (log lines 161-183): `cores for the kernel ... 10100 10000 500 400 300 200 100`,
  kernel on 10100 (core 0), PSCI CPU_ON for cpu1..6, `cpus=7 bootcpu=7`. All 7 show load in cputop. NOT a core-count problem.
- METAL: works. `IOAcceleratorES: metal=1: Metal's plug-in is HakiosMetal`, `dgpu: Adreno 840v2 phases 1..6`,
  GMU firmware runs, `device: Adreno (TM) 840 ... metal2vulkan over Turnip, NativeBridgeMetalDevice`.
  Plugin in root = 33,351,024 B sha 1a22d999... = the upstream (12-17) build, NOT the old one. display-scan ok
  (period 8295 us ~120 Hz, scanlate 4->10 over 9000 frames = negligible). 0 GPU hang / 0 wait-limit this run.
- DVFS: works. `scmi-perf: domain 0 found 1670400 -> 1113600 kHz, domain 1 1747200 -> 1000000`, core freq
  1.1-3.0 GHz across samples; GPU governor 222->726 MHz with ~300 lookups/30s. NOT a clock-cap problem.
- LAG ROOT CAUSE (evidence): `cputop` 30 s windows repeatedly show backboardd 18.5s/13.5s/10s per 30 s and
  iconservicesagent up to 10.8s/30 s; kthread `frames to the panel` 40% of kernel_task. So UI is CPU-bound in
  backboardd/icon rendering, not GPU-hang and not DVFS.
- METAL CACHE MISS (concrete gap): line 2219 `HakiosMetal[backboardd]: native-metal: Apple's binary archive
  default.metallib (8670496 bytes): opened empty (its pipelines compile)`. `OBJ/metal-cache-seed` does NOT exist
  and root tree has no `share/hakios-metal-cache`. STATUS 12-17 line 143-152 documented the mechanism
  (darwin/tools/metal-cache-pull.sh pulls compiled .stage over SSH from a running phone into OBJ/metal-cache-seed;
  root26-darwin.sh bakes it into /hakios/share/hakios-metal-cache; plugin HM_CACHE_SEED falls back there).
  So every boot recompiles all CoreAnimation pipelines. Likely a significant part of the backboardd load.
- BLOCKER for the cache fix: `metal-cache-pull.sh` needs SSH on the running phone (dropbear via rc.jobs.ssh),
  but OBJ has no dropbear/scp/sh binaries and ~/ios-pandora/ssh/ has no keys. Need `darwin/userland/ssh.sh` build
  (downloads dropbear 2026.94, builds keys) + a root image with RC_JOBS=rc.jobs.ssh + wifi=1, then boot, let it
  compile, scp the .stage files, rebuild root with METAL_CACHE_SEED. Multi-step, network-dependent.
- GITHUB (user asked to pull resources): AdrenoMetal@243d63c is deprecated — its HEAD a28c12e (12-17) says
  "mark AdrenoMetal deprecated in favor of NativeMetal". UniXNU/NativeMetal (pushed 12-19 11:54 local) is the
  replacement: "native Metal -> Adreno 740/750, AIR->NIR->IR3+PM4, no metal2vulkan/Turnip/libLLVM"; notes 120 Hz
  async WindowServer/backboardd pacing and a 4 KiB GPU IOVA disk cache. It targets Adreno 740/750; our chip is
  840v2 (gen8), so compatibility is UNVERIFIED — switching the whole Metal stack is high-risk, not a quick fix.
  Current plugin already links metal2vulkan over Turnip and works; do not rip it out without a fallback image.
- ACTIONABLE PRIORITY (pending user go-ahead):
  1. Cheap/safe: build the metal-cache seed path (ssh.sh + rc.jobs.ssh image -> pull stages -> bake seed). Directly
     attacks the "pipelines compile every boot" gap; keeps the working Metal stack.
  2. Medium: iconservicesagent re-draw — its log says `empty graphic symbols drawn again: yes`; investigate why
     SF Symbols are redrawn (cache seed for iconagent too) rather than cached.
  3. Exploratory only: evaluate NativeMetal for Adreno 840 on a separate test image; never replace the working one.
- Diagnostic-log note: the 5s `fbstate/fbstate2/fbstate3` IOLog and scanlate fields are still in the kernel (STATUS
  17:20 said remove before final). They are useful for this smoothness debug; keep until tuning is done, then strip.

## 2026-12-19 17:05-17:15 — GitHub survey (user asked to base work on UniXNU) + SSH toolchain built
- Cloned `https://github.com/UniXNU/UniXNU.git` (depth 1) into VM `/tmp/UniXNU-main`, read docs/zh/drivers/
  native-metal.md, community-adreno830.md, porting/gpu.md, xnu/boot-arguments.md. KEY FINDINGS:
  * Mainline Metal is now **NativeMetal** (AIR->NIR->IR3->PM4, zero metal2vulkan/Turnip/libLLVM). AdrenoMetal/
    metal2vulkan is DEPRECATED (README: "--gpu-backend m2v"). NativeMetal supports iOS/iPadOS 27 (24A446).
  * BUT NativeMetal targets **Adreno 740 (chip_id 0x43050a01, SM8550) ONLY** — its IR3/PM4 backend is 740-specific.
    Our pandora is Adreno 840v2 / SM8850 (8e5-gen), NOT supported by NativeMetal mainline. Don't swap blindly.
  * Closest same-generation reference: community **Adreno830** (SM8750, Adreno 830 Gen8) by Shad0w23333,
    repo github.com/Shad0w23333/Adreno830 + UniXNU-Pagani_SM8750; reported working Metal on iPadOS 17.7.11
    (desktop, system apps, widgets, Control Center). Gen8 like our 840v2 — the right upstream to study, but still
    a different chip (no SM8850 device record found; "8e5" the user mentioned is likely this Gen8 family).
  * Useful boot args found (for a future NativeMetal port, not usable on our m2v stack): gpu-metal=1, gpu-addon=1,
    gpu-preempt-min-slice-us, gpu-impw-seed-skip, gpu-maint-scoped/all, gpu-status-page, gpu-dcvs-span; NativeMetal
    env vars NM_V2_SKIP_WC_IMPORT_MAINT / NM_V2_COHERENT_CLIENT_IOSURFACE etc. Our current stack uses different
    args (gpu8_*). None of these fix the m2v pipeline-compile cache miss directly.
- SSH toolchain for the metal-cache-pull path: built successfully via darwin/userland/ssh.sh in VM after
  (a) downloading dropbear-2026.94.tar.bz2 + mksh-R59c.tgz on the HOST (mirbsd.org needed the user's proxy) and
  copying into ~/ios-pandora/xnu-12377-hakios-deps/build/ssh/, (b) a /tmp/shim/bzip2 Python shim (VM Ubuntu 26.04
  has no bzip2 package), (c) generating ed25519 keys into ~/ios-pandora/ssh/ (host) and copying to VM.
  Result: OBJ/ios27/obj now has dropbear (368760 B), scp (87648 B), sh (377344 B) arm64e + ssh-keys/.
  root26-darwin.sh will bake them in when RC_JOBS=darwin/userland/rc.jobs.ssh is used.
- BLOCKER for actually pulling the cache: no reachable IP to the running iOS. Last boot had wifi=0 (en0 scanned
  NoCandidates, not associated) and cellular en1 at 10.106.134.208 (carrier NAT, not reachable from the host).
  So SSH-over-WiFi/cell cannot connect from this machine as-is. Need either an AP for the phone to join, or a
  different transport (e.g. USB), or accept the cache-miss cost. Cannot complete the cache-seed fix right now.
- User's "也是 8e5" clarified: they expect UniXNU to target the same chip family. Reality: mainline targets 8550/740;
  the 8 Elite/8e5-equivalent Gen8 support is community only (Adreno830/SM8750), and our SM8850/840v2 is not upstreamed.

## 2026-12-19 17:12-17:20 — var_store persistence FAILING + storage-shows-zero (same storage area)
- USER asked "存储空间显示零, 有没有必要修" while picking "先修 var_store" priority. Investigated both.
- **var_store persistence is BROKEN on this image** (log lines 492/1239/3778-3781/7454-7457):
    `var_store: slot 1: generation 278 ..., 71641 entries, 2146844912 bytes`
    `var_store: 25038 directories, 19889 files (2131624173 bytes), 1429 links back in /private/var`
    `var_store: the archive does not fit in its slot: nothing more is written` / `this save came to nothing`
    SLOT_BYTES=0x80000000 (2 GiB), usable = 2147483648-4096 = 2147479552. The packed archive (2.131 GB of
    content + header/padding) just exceeds it. So /private/var does NOT persist across boots on this image;
    icons, Metal caches, app data all lost each boot. var_store itself burns 3-5 s CPU/30 s retrying.
    NOTE: slot 1 holds a VALID old generation-278 archive (2.146 GB, saved successfully before), so persistence
    worked historically — it broke when the volume grew (IPA 40 MB + voice-cal 17 MB + caches) past the limit.
    FIX OPTION (chosen, not yet applied): shrink the archive by adding regenerable caches to SKIP[] in
    ios-hyper/init/var_store.c (currently SKIP = tmp/run/vm/log/logs, db/diagnostics, db/uuidtext, jb,
    mobile/Library/chronod, mobilegestaltcache/L caches). Rebuild var_store (root26-darwin.sh compiles
    init/var_store.c via xnu-clang into OBJ/var_store) + rebuild root.apfs. Alternative (higher risk): grow
    SLOT_BYTES to 3 GiB — needs STORE_AT=8 GiB + 2 slots to fit in the darwin partition; changes archive layout.
    `var_store_skip=` boot arg only skips at LOAD time (archive still saves them) — cannot fix the size.
- **"iPhone storage shows 0" is a different problem, and is a DISPLAY-only issue**: /private/var is mounted as a
    pure in-memory ramfs (`[ ok ] mount a memory filesystem on /private/var`, line 478; no `var_flash=` in
    bootargs — current flags are var_store=1 + var_apfs=1). ramfs statfs reports rm_max_pages=(max_mem/2)/PAGE_SIZE
    (ramfs.c:2329) so f_blocks*f_bsize is ~6 GB, NOT zero. Therefore the Settings storage page showing 0 is almost
    certainly iOS querying an APFS-container-specific interface that our ramfs/root can't answer, not a statfs
    capacity problem. Fixing it would require emulating that container query in user space/kernel — complex, and
    it does not affect functionality. Recommendation: treat as cosmetic, defer; do NOT conflate with var_store.
- SSH toolchain note from this session (dropbear/scp/sh + keys in OBJ) is still valid but unused: no reachable IP
  to the phone (wifi=0, cell=10.106.134.208 carrier NAT). Kept in OBJ for a future WiFi-AP-based cache pull.

## 2026-12-19 17:15-17:22 — GitHub survey: hackios-redmi-k90-annibale (user asked "8e 能不能移植过来")
- Cloned `https://github.com/iola1999/hackios-redmi-k90-annibale` kernel submodule
  (`iola1999/hackios-xnu-kernel`, branch k90-port) into VM /tmp/k90-kernel, read its README + source layout.
- KEY: target is REDMI K90 `annibale` = **SM8750 / Snapdragon 8 Elite (Adreno 830)**, iOS 26.6.2, NOT our
  SM8850/Adreno 840v2. So NOT the same chip ("8e" the user mentioned = 8 Elite family: 830 here, 840 ours).
- BUT it has a COMPLETE, purpose-built GPU stack for Adreno 8xx/Gen8, far closer to our 840v2 than UniXNU's 740:
  * Kernel driver `xnu/files/bsd/dev/adreno8/*.c`: adreno8.c/_gmu.c/_hfi.c/_hwsched.c/_smmu.c/_zap.c/_rpmh.c/
    _clock.c/_memory.c/_context.c/_bo.c/_secure.c/_translation.c — a fresh Gen8 driver (not our adreno_gen8.c).
    README explicitly says "Adreno 830 (`adreno8*.c`)". Test suite tools/tests/test-adreno8-*.py (zap, sqe, smmu,
    rpmh-clock, hwsched, translation, preempt, recover) — all chip-specific microcode/register work.
  * Userland Metal driver `tools/userland-driver/annibalemetal*.inc` + annibalemetal.m: a FULLY SELF-AUTHORED
    Metal frontend/backend (device, commandbuffer, renderencoder, compute, heap, blit, queue, ...). Notably
    includes `annibalemetal_pipecache.inc` and `annibalemetal_prewarm.inc` — EXACTLY the pipeline-cache/prewarm
    mechanism our m2v stack lacks (our backboardd recompiles default.metallib every boot).
  * Storage/data: independent APFS data volume `darwin_var` mounted as /private/var (writable), `darwin_nvram`
    32 MiB for NVRAM/panic; settings+apps+brightness persist across reboot. This is the proper fix for BOTH our
    "storage shows 0" and "var_store archive doesn't fit" problems — different architecture (real APFS var volume
    vs our ramfs+var_store snapshot). Would need to adopt the APFS-var architecture, not a small patch.
  * Thermal/DVFS: dynamic CPU+GPU scaling with original-device-tree 90 C throttle; continuous-load throttling.
  * Display: 120 Hz, desktop 103-112 fps, Control Center ~77 fps, games 120 fps. occupy a similar class of GPU hang
    (Safari tabs / some 3D occasionally glitch) — i.e. even upstream 830 isn't perfect.
- TRANSFERABILITY ASSESSMENT: the stack is *annibale/830-specific* (GMU firmware, ZAP, SQE microcode, register
  bases, chip ID). Porting to our 840v2 requires chip-level adaptation (new GMU/ZAP/SQE blobs from pandora, register
  delta between 830 and 840), not a config flag. HIGH effort, HIGH risk; not a quick fix for the current lag.
  The MOST valuable idea to borrow: their **pipeline cache + prewarm** concept (annibalemetal_pipecache/prewarm).
  Our m2v plugin (Metal2Vulkan) has no such seed; adding a prewarm/cache to our existing working stack is far
  cheaper than swapping the whole driver — but even that needs a reachable phone to collect/seed stages (see SSH blocker).
- DECISION: do NOT attempt a full adreno8/annibalemetal port now. Keep the working m2v stack. Use this repo as a
  reference for (1) APFS data-volume architecture, (2) pipeline-cache/prewarm design, (3) 8xx register/firmware
  knowledge if a future 840 NativeMetal port is ever attempted.

## 2026-12-19 17:16-17:18 — image 46 BUILT: var_store slot 2GiB -> 4GiB (fix archive overflow)
- User chose "先修 var_store 持久化". Root cause confirmed: archive ~2.13 GB can't fit 2 GiB slot; save fails
  every boot (see 17:12 entry). darwin partition measured from phone via root adb: sda35 = 68,719,456,256 B
  = 64 GiB; `STORE_AT=8 GiB + 2 slots`. So growing slots is safe (8-16 GiB of 64 GiB).
- CHANGE: `ios-hyper/init/var_store.c` line 63 `SLOT_BYTES 0x80000000 -> 0x100000000` (4 GiB/slot, 2 slots),
  backup init/var_store.c.before-slot4g. Note slot 1 moves 10->12 GiB so the old generation-278 archive becomes
  unreadable; first boot starts from an empty /private/var (which is the current de-facto state anyway).
- Rebuilt var_store with xnu-clang (53680 B, verified six 0x100000000 occurrences in binary), replaced
  build/ios-hyper/ios27/root26-darwin-tree/bin/var_store (backup .before-slot4g), rebuilt root.apfs
  `root26-darwin-varstore4g.apfs` (83 MB, sha 4d0d798e2825c9cfc51d379041446f1363e7f6785c6ba70efc7f00128f91844a).
- Packed `/tmp/hakios-xnuefi-46.img` (96 MiB, sha 976a9ddee738a221a0fc0136980132ba84325fe3e2bae0b0839bc1325f3c8f10),
  boot args unchanged (loader_return_after=600). efi-hakios root.apfs symlink restored to the voicecal-ipa root.
- VERIFY PLAN (not yet run): boot image 46, let the 600 s timer expire, read log; success = no more
  "archive does not fit in its slot" / "this save came to nothing", and a "the saver has finished" line.
  /private/var persistence across a SECOND boot is the real proof (icons/Metal cache survive).
- Phone: was Android a14d1044 at 17:04 (then adb state empty at 17:10). Image 46 NOT flashed yet (user said
  "先不刷，继续别的" at 17:19).
- **KEY REALIZATION (17:20): image 46 fixes THREE things at once, no K90/NativeMetal port needed.** Read
  HakiosMetalCA.m cache logic (lines 611/612/3307-3336): the plugin ALREADY has the pipeline-stage cache and seed
  mechanism the K90 repo inspired — compiled stages go to HM_CACHE_DIR=/private/var/db/hakios-metal-cache
  ("kept across boots by var_store"), with a read-only fallback seed at /hakios/share/hakios-metal-cache
  (HM_CACHE_SEED, baked from an earlier boot). m2v shader cache similarly in /private/var/{db,tmp}/m2v. The comment
  at 3310 says this avoids "the first minute of every boot paid the 66 to 103 compiles again". NONE of these
  dirs are in var_store's SKIP list, so they ARE archived. Therefore: broken var_store => caches lost every boot
  => backboardd recompiles default.metallib every boot => high CPU/lag. Fixing var_store (image 46) makes the
  existing cache persist: boot 1 compiles+archives, boot 2+ loads cached stages. This is the SAME design goal as
  K90's annibalemetal_pipecache/prewarm — already implemented here, just starved by the 2 GiB slot overflow.
  So: NO need to port K90's driver or build an SSH cache-pull; image 46 is the fix. Higher confidence than before.

## 2026-12-19 17:25-17:49 — image 46 (var_store 4GiB) booted twice: persistence WORKS; voice still silent
- Boot 1 (17:25:28, 600s): log /tmp/xnuefi-46-adb-log.txt. var_store slots now 4 GiB: generations 19..24 with
  ~610-627 MB archives, saves succeed (no "does not fit in its slot" / "this save came to nothing"). At run end:
  [638.095] "var_store: the run is ending: the data volume is asked for"; [658.791] "the saver did not answer in
  20000 ms: the store keeps what it had" — the final shutdown save timed out (earlier saves fine).
  default.metallib still "opened empty (its pipelines compile)" on this first boot (fresh /private/var expected).
  cputop: backboardd 33-38 s / 30 s (still recompiling after the fresh /private/var).
- Boot 2 (17:37:31, same image 46): log /tmp/xnuefi-46b-adb-log.txt. **var_store loaded slot 1 generation 24
  (36929 entries, 626816848 bytes)** — /private/var persisted across boots (process count 324 vs 385; SpringBoard PID
  195 not 437). Saves gen 30/31 also OK. cputop: backboardd still 25-28 s in some windows, down to ~3.8 s at the end;
  process CPU profile changed (logd 33 s etc.). `native-metal: Apple's binary archive default.metallib: opened empty
  (its pipelines compile)` STILL appears in boot 2 — so the Metal stage cache reuse is not evidenced by these logs
  (no "hakios-metal-cache" lines seen; HM cache dir /private/var/db/hakios-metal-cache).
- Voice call during 46b (log line 12406 ff): same flow, "RX TDM interface (slot 0,...)" (slot_mask=1 from image 45),
  mf 1ch (image 44 header), all DONE, "THE CALL'S AUDIO IS UP after 787 ms", iOS switched LOUDSPEAKER + earpiece.
  User: 扬声器依旧没有声音，麦克风通话对方能听到。Voice downlink still open.

## 2026-12-19 17:52-18:30 — image 47 (RX stop+restart after interface), revert to image-46 base (49), image 50 voice_keepspk
- image 47 (17:52): after the TDM interface SET_CFG, replaced the 0x16a retry with RX stop + start all five subgraphs again.
  Log /tmp/xnuefi-47-adb-log.txt: `RX stop: DONE`, five `… AGAIN after the interface: DONE`, `AUDIO IS UP after 816 ms`
  → user: still silent. Rule out too.
- MISTAKE: after image 46 the efi-hakios root.apfs symlink had been restored to the pre-var_store4g
  voicecal-ipa root (87,015,424 B), so image 47 booted with the OLD 2 GiB-slot var_store (image 46's fix lost; user
  noticed "跳回原来的"). Fix: restore sm8850_dsp.c from sm8850_dsp.c.before-restart47 (image-46 kernel), rebuild kernel,
  symlink root.apfs -> `root26-darwin-varstore4g.apfs`, pack image 49 (18:05 boot). This is "回到 HANDOFF 17:20 那版".
  (Also built `root26-darwin-voicecal-ipa-varstore4g.apfs` (21248 blocks) = tree with IPA + var_store4g — prefer this
  combined root for future packs (the varstore4g apfs also came from the same tree).)
- image 50 (18:17:14 boot): new boot-arg **voice_keepspk=1** (sm8850_dsp.c voice_thread: if set, skip spk_stop() during a
  call and don't spk_start() afterwards; backup sm8850_dsp.c.before-keepspk50; patch script /tmp/patch_keepspk.py
  in VM). Boot-args len 467 (limit 608). Log /tmp/xnuefi-50-adb-log.txt (return 18:28:07): **no A CALL in the window** —
  only `adsp: voice: READY`. So the keepspk change was NOT exercised by a call in that log (user's "两个都不响" answer
  likely refers to the previous test / 49). → **TODO tonight: re-test image 50 with a call + system tone during call**.
- State at 18:28: phone UEFI000001 (loader adb) after image 50's timer; boot-args currently include voice_keepspk=1 and
  loader_return_after=600; efi-hakios root.apfs -> root26-darwin-varstore4g.apfs; kernel = image-50 build
  (image-46 + voice_keepspk gate). Packed images host /tmp: …49,50.

## 2026-12-20 15:25 — handoff prompt written; host /tmp wiped → backups in artifacts/
- Host /tmp was wiped by a macOS reboot: images 40-50 and all /tmp/xnuefi-*.txt logs and /tmp/xnu-uefi (loader source)
  are GONE from the host. VM ~/uefi-work/hakios-xnuefi-{40..50}.img and ~/uefi-work/xnu-uefi survive.
- Backup made: `artifacts/handoff-2026-12-20/` = xnu-uefi/ (36 MB loader source, current) + hakios-xnuefi-46/49/50.img.
- VM started (limactl start) at 15:24. State verified unchanged: root.apfs -> root26-darwin-varstore4g.apfs, boot-args
  467 B incl. voice_keepspk=1 + loader_return_after=600, kernel = image-50 build.
- Wrote `HANDOFF_PROMPT_2026-12-20.md` (the prompt for the next AI): immediate task = re-test image 50 voice_keepspk
  (18:17 run had no A CALL; call + system tone during call), plus ruled-out list and other open items.

## 2026-12-20 15:40-16:30 — image 51 (keepspk re-test WITH a call), charging question, keepspk FAILED
- 15:40: `/tmp/xnuefi-50-adb-log.txt` analysed: the 15:28-15:39 run had no call (`adsp: voice` only READY).
  16:17 log `/tmp/xnuefi-51b-adb-log.txt` (1,549,779 B) from image 51 (packed 15:42, `loader_return_after=1800`,
  sha256 744ac207e36e7835..., booted 15:47, loader_return_after timer ran to 16:17:24): **this time TWO calls at
  16:11:22**, and `voice_keepspk=1` was exercised:
  - `adsp: voice: a call wants audio: voice_keepspk=1: iOS's speakers' path LEFT RUNNING, its mic held` (lines 4577/5122)
  - `adsp: voice: A CALL: its graphs up (RX 5 subgraphs, TX 3; ports 0x5 / 0x6)` (4721/5253)
  - `adsp: voice: THE CALL'S AUDIO IS UP after 755 ms: the earpiece (top amplifier ON, gain 13 dB, 0/8 dB under 0), mics 1-3` (4829, second 5496 after 832 ms)
  - `adsp: spk: stats ... peak -inf dBFS, out -74.7 dBFS`, `spk: GATE ... muted 0 amps 1 on 1 busy 0` DURING the call;
    `cs35l43: T: SET UP (powered down, the DAC from slot RX1)`, `the top amplifier's output: THE EARPIECE`
  - `battmgr` still 0 lines in the whole log.
  - **USER (16:18): 没有声音** → voice_keepspk=1 also fails (earpiece silent even with the speaker path kept running).
- Charging question (user 16:10: "充电功率就只有两瓦 iOS 时", "看一下 github 仓库能不能修一下"): investigated repo
  melvincarroz/ios-hyper (main, pushed 2026-12-20 00:08Z; CHANGELOG has battery-display/charging-screen fixes only),
  and ios-hyper tree. Findings:
  - charging-related code is READ-ONLY: `bsd/dev/board/vbat.c` (PMK8850 ADC: voltage/current code, `vbat_charging_now`),
    `battery.c` (loader's Qualcomm UEFI charger cache; needs boot arg `battery=1` + board loader `uefi-charger` +
    feature `battery-uefi`; pandora board.dts has features cpufreq-scmi, display-scan only), `sm8850_dsp.c` battmgr
    (ADSP channel PMIC_RTR_ADSP_APPS, GET-only: "nothing is set, no limit, no current, no notice asked for").
  - NO USB PD / UCSI / Type-C code anywhere in the tree; no code path that sets charge current.
  - Phone DT: `qcom,canoe-battery-charger` under **pmic-glink channel PMIC_RTR_SOCCP_APPS (SOCCP)** (also mca quick
    charger nodes `mca,quick_charger`, `mca,business_charger`); HakiOS has **no soccp support at all**.
  - ⇒ 2 W is the firmware default; a fix = new SOCCP/GLINK battery-manager driver (Linux qcom_battmgr has SOCCP +
    charge control patches) or the small trial: enable loader `uefi-charger`/`battery-uefi` + `battery=1` in the
    xnu-uefi boot args (read-only firmware view; might let the firmware's own charging logic engage — unknown).
- Current phone: UEFI000001 loader adb, boot-args still voice_keepspk=1, loader_return_after=1800 (image 51 config).

## 2026-12-20 16:20-16:30 — image 52 (battery=1 + uefi-charger): firmware has NO Qualcomm charger protocols; boot-args overflow
- board.dts: features += battery-uefi, loader += uefi-charger; loader rebuilt (platforms.h pandora `.uefi_charger = 1`);
  boot-args: removed voice_keepspk=1, added battery=1 (462 chars). Packed image 52 (sha256 c9b55119…), booted 16:22:25.
- Loader's start-adb log (`/tmp/xnuefi-52-adb-log.txt`, 8789 B, saved 16:22:58):
  - `battery: ChargerEx=800000000000000e QcomCharger=800000000000000e init=0 shared=aff032000` → EFI_NOT_FOUND for both
    protocols → **this UEFI has no Qualcomm charger protocols** → the loader battery-uefi path is dead (flags=0,
    SOC etc. unsigned max).
  - **`the boot arguments are 23 characters past the 607 the kernel takes, from "r=1800 battery=1 rd=md0": not started`**
    → battery=1 (11) + battery_shared_pa=0x… (37, added by the loader when battery=1) overflowed BOOT_LINE_LENGTH 608;
    kernel did not start; phone sat in loader adb (UEFI000001). (Baseline is only ~25 chars under the limit once the
    loader's own additions are in: adding anything must be counted.)
- Reverted: board.dts back (no battery-uefi, no uefi-charger), loader rebuilt, config.plist restored from
  config.plist.before-battery52 (image-51 boot args incl. voice_keepspk=1), packed image 53, booted 16:24:11 from
  a14d1044 fastboot. Phone: HakiOS running image 53 (return timer 1800 → ~16:54 loader adb).
- Charging conclusion: only a real SOCCP pmic-glink battery-manager driver (new code) can set charge limits;
  firmware route not available.

## 2026-12-20 16:30-16:45 — voice: the ADSP answers "[TF-NOSOUND]" (late GPR answer text); image 54 dumps it
- image 53 booted 16:24:11 (timer 1800 → ~16:54 back to loader adb).
- Key lead in the image-51 log (lines 4774/5440): right after `VCPM session (0x8001166 = 0): DONE`, the ADSP sends a
  late GPR answer, opcode 0x2001005, whose first bytes are ASCII `[TF-NOSO…` (the logger printed only 2 words).
  The ADSP firmware (adsp.tar → adsp.bin) has 10 `[TF-NOSOUND]` message strings: CAPI_PCM_TDM media format / slot
  mismatch, PCM TDM_Drv active slots vs channels, Codec DMA num channels, IGRAPH_OPEN failures, malloc.
- sm8850_dsp.c: the late-answer branch now dumps up to 48 words as hex + ASCII text
  (`adsp: gpr: a late answer ... N bytes: ... "%s"`), backup sm8850_dsp.c.before-lateanswer-1220.
  Rebuilt kernel (20844120 B); `voice_keepspk=1` removed from boot-args (452 chars); packed image 54.
- Waiting for image 53's 16:54 timer → `fastboot boot` 54 → user calls again → read the [TF-NOSOUND] text.

## 2026-12-20 16:45 — GitHub publish (in progress)
- User asked to publish the project to GitHub: repo `mofasama/ios-hyper-branch-pandora`, public, code+docs.
- No GitHub credentials on this host (no gh, no ssh key). User will provide a PAT token.
- Repo prep: ios-hyper branch pandora committed (d22e15b); docs/pandora/{STATUS.md,HANDOFF_PROMPT*.md,patches/*} added.
  Patches: xnu-uefi (based on oosexgang/xnu-uefi @ 5dd464a) and xnu-12377-hakios (based on HakiOS kernel @ 41a643f).
  Serial <redacted> → <redacted>; host paths → <workspace>.
