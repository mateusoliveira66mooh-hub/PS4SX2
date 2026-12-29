#!/usr/bin/env bash
# Experimental PS4SX2 package (AI-assisted): reuse the already-built eboot
# and the repo's public resources. Never stage external firmware, games,
# BIOS, Piglet modules or sample right.sprx files.
set -euo pipefail
[[ $# == 4 ]] || { echo "Usage: $0 EBOOT SOURCE OUT GP4_FIXER" >&2; exit 2; }
eboot="$(realpath "$1")"
src="$(realpath "$2")"
mkdir -p "$3"
out="$(realpath "$3")"
fixer="$(realpath "$4")"
: "${OPENORBIS:?Provide the public OpenOrbis SDK}"
tools="$OPENORBIS/bin/linux"
PKGTOOL="${PKGTOOL:-$tools/PkgTool.Core}"
export DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1

test -s "$eboot"
branding="$(dirname "$(realpath "$0")")/branding/ps2online-icon.png"
test -s "$branding"
# Original app icon, supplied by the packaging checkout (AI-assisted).
python3 - "$branding" <<'PY'
import struct, sys
with open(sys.argv[1], "rb") as f:
    header = f.read(29)
assert header[:8] == b"\x89PNG\r\n\x1a\n" and header[12:16] == b"IHDR"
assert struct.unpack(">II", header[16:24]) == (512, 512)
assert header[24:29] == bytes((8, 2, 0, 0, 0)), "Expected RGB8 non-interlaced PNG"
PY
sha256sum "$branding"
test -s "$src/bin/resources/GameIndex.yaml"
test -s "$fixer"
test -x "$PKGTOOL"
test -x "$tools/create-gp4"
stage="$(mktemp -d)"
trap 'rm -rf "$stage"' EXIT
mkdir -p "$stage/sce_sys"
cp "$eboot" "$stage/eboot.bin"
cp "$branding" "$stage/sce_sys/icon0.png"
# Copy only known resource types from the exact build's source tree.
cp -R "$src/bin/resources" "$stage/resources"
# Optional achievement sounds are not needed for first-boot testing.
rm -rf "$stage/resources/sounds"
if find "$stage" -type l -print -quit | grep -q .; then
    echo "Refusing symlink in package stage" >&2
    exit 1
fi
if find "$stage/resources" -type f \( -iname '*.bin' -o -iname '*.iso' -o -iname '*.chd' -o -iname '*.elf' -o -iname '*.prx' -o -iname '*.sprx' -o -iname '*.pkg' -o -iname '*.rom' -o -iname '*.key' \) -print -quit | grep -q .; then
    echo "Unexpected binary in resource folder" >&2
    exit 1
fi
find "$stage" -mindepth 1 -type d -empty -delete

# Plain homebrew launch parameters, with PS4-Kit's conservative default
# (no forced PS4 Pro/NEO mode). Preserve the repo's existing title ID.
title_id=PCSX00002
content_id=IV0000-PCSX00002_00-PCSX2PS400000000
version=00.06
sfo="$stage/sce_sys/param.sfo"
"$PKGTOOL" sfo_new "$sfo"
set_entry() { "$PKGTOOL" sfo_setentry "$sfo" "$1" --type "$2" --maxsize "$3" --value "$4" >/dev/null; }
set_entry APP_TYPE Integer 4 1
set_entry ATTRIBUTE Integer 4 0x2
set_entry CATEGORY Utf8 4 gd
set_entry SYSTEM_VER Integer 4 0
set_entry APP_VER Utf8 8 "$version"
set_entry CONTENT_ID Utf8 48 "$content_id"
set_entry DOWNLOAD_DATA_SIZE Integer 4 0
set_entry TITLE Utf8 128 "ps2.online"
set_entry TITLE_ID Utf8 12 "$title_id"
set_entry VERSION Utf8 8 "$version"

(
    cd "$stage"
    "$tools/create-gp4" -out pkg.gp4 --content-id="$content_id" --path .
    python3 "$fixer" pkg.gp4
    "$PKGTOOL" pkg_build pkg.gp4 "$out"
)
pkg="$out/$content_id.pkg"
test -s "$pkg"
# Validate package signature and that a real output was written.
python3 - "$pkg" <<'PY'
from pathlib import Path
import sys
p = Path(sys.argv[1])
with p.open('rb') as f:
    if f.read(4) != b'\x7fCNT':
        raise SystemExit('Invalid PS4 package magic')
if p.stat().st_size < 1024:
    raise SystemExit('Package is unexpectedly small')
print(f'Experimental package: {p} ({p.stat().st_size:,} bytes)')
PY
