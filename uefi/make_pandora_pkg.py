#!/usr/bin/env python3
"""Create uefi/pandoraPkg and uefi/build-pandora.sh from the Xiaomi 17 Pro Max (popsicle) package."""
import os
import shutil
import sys
from pathlib import Path

UEFI = Path(__file__).resolve().parent
SRC = UEFI / "popsiclePkg"
DST = UEFI / "pandoraPkg"

if not SRC.is_dir():
    sys.exit(f"no {SRC}")
if DST.exists():
    shutil.rmtree(DST)
shutil.copytree(SRC, DST)

for old, new in (("popsicle.fdf", "pandora.fdf"), ("popsicle.dsc", "pandora.dsc"), ("popsicle.dec", "pandora.dec")):
    if (DST / old).exists():
        (DST / new).unlink(missing_ok=True)
        (DST / old).rename(DST / new)

text_ext = {".fdf", ".dsc", ".dec", ".inc", ".inf", ".txt", ".py", ".c", ".h"}
for p in DST.rglob("*"):
    if not p.is_file() or p.suffix.lower() not in text_ext:
        continue
    try:
        s = p.read_text(encoding="utf-8")
    except UnicodeDecodeError:
        continue
    s = s.replace("popsicle", "pandora").replace("Popsicle", "Pandora")
    s = s.replace("17 Pro Max", "17 Pro")
    s = s.replace("2509FPN0BC", "25098PN5AC")
    # Simple Frame Buffer: the 17 Pro's panel is 1220 x 2656
    s = s.replace("PcdFrameBufferWidth|1200", "PcdFrameBufferWidth|1220")
    s = s.replace("PcdFrameBufferHeight|2608", "PcdFrameBufferHeight|2656")
    p.write_text(s, encoding="utf-8")

src_txt = DST / "FdtBlob" / "Source.txt"
if src_txt.exists():
    src_txt.write_text(
        "SOURCE: live device tree of the Xiaomi 17 Pro (pandora), /sys/firmware/fdt under HyperOS 4\n"
        "(OS4.0.10.0.XBLCNXM); pulled by tools/ios-hyper/phone/pull-phone.sh\n",
        encoding="utf-8",
    )

# build-pandora.sh: the popsicle build script with the same device-name rename
build_src = UEFI / "build.sh"
build_dst = UEFI / "build-pandora.sh"
s = build_src.read_text(encoding="utf-8")
s = s.replace("popsicle", "pandora").replace("Popsicle", "Pandora").replace("17 Pro Max", "17 Pro")
anchor = '[ $FETCH_ONLY = 0 ] || { echo "  Mu-Silicium: $MU (at $PIN, patched)"; exit 0; }\n'
if anchor not in s:
    sys.exit("build.sh: the fetch-only exit line was not found")
insert = (
    "\n# pandora uses the same Mu-Silicium UEFI FD/boot-image layout as popsicle; the patched popsicletoml\n"
    "# is copied under pandora's name so build_uefi.py -d pandora has its UEFI FD base/size (same 0x300000).\n"
    '[ -f "$MU/Resources/Configs/pandora.toml" ] || cp "$MU/Resources/Configs/popsicle.toml" "$MU/Resources/Configs/pandora.toml"\n'
)
if "Configs/pandora.toml" not in s:
    s = s.replace(anchor, anchor + insert, 1)
build_dst.write_text(s, encoding="utf-8")
os.chmod(build_dst, 0o755)

print(f"created {DST.name} ({sum(1 for _ in DST.rglob('*') if _.is_file())} files) and {build_dst.name}")
