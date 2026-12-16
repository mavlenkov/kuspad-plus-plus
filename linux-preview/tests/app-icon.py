"""Verify the effective window icon is the approved Кусьпад++ artwork.

Regression for the portable-build defect: when an older system-wide package
still occupies /usr/share/icons/hicolor, a QIcon::fromTheme lookup prefers its
stale chameleon in every size slot. The port now installs the embedded
branding/kuspad.ico frames directly, but this test makes the contract
executable end to end:

  1. compile tests/app-icon.cpp as an LD_PRELOAD probe and run the real binary
     offscreen on an isolated profile — the probe renders the EFFECTIVE
     windowIcon at each of the six slots and dumps straight RGBA bytes;
  2. extract the reference artwork with the very script the package builder
     uses (packaging/ico-extract.py) and decode the six PNGs it writes;
  3. compare every slot pixel by pixel. Qt internally premultiplies alpha, so
     the round trip to straight alpha may round colour channels by a unit or
     two — the tolerance is ±2 per colour channel while the alpha byte must
     match exactly. Dimensions are exact, the frame count must cover all six
     slots and the application must exit cleanly.

A hostile mismatch (e.g. a solid-colour foreign icon) differs in most pixels
and can never hide inside the tolerance, and a degenerate fully transparent
layer is rejected on the reference side outright.
"""

import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import zlib

PREVIEW = Path(__file__).resolve().parents[1]
REPO = PREVIEW.parent
sys.dont_write_bytecode = True

SIZES = (16, 32, 48, 64, 128, 256)
COLOUR_TOLERANCE = 2


def compile_probe(directory):
    probe = directory / "appicon.so"
    result = subprocess.run([
        "c++", "-std=c++17", "-fPIC", "-shared", "-Wall", "-Wextra", "-DSCINTILLA_QT=1",
        f"-I{REPO / 'scintilla/qt/ScintillaEditBase'}", f"-I{REPO / 'scintilla/include'}",
        f"-I{REPO / 'scintilla/src'}", f"-I{REPO / 'PowerEditor/src'}",
        str(PREVIEW / "tests/app-icon.cpp"), f"@{PREVIEW / 'work/qt-widgets.flags'}", "-o", str(probe)],
        capture_output=True)
    assert result.returncode == 0, f"probe build failed: {result.stderr.decode()[-400:]}"
    return probe


def decode_png(data):
    """Decode the PNGs written by packaging/ico-extract.py (or passed-through
    PNG frames): 8-bit RGBA, arbitrary scanline filters."""
    assert data[:8] == b"\x89PNG\r\n\x1a\n", "not a PNG"
    pos = 8
    width = height = None
    idat = bytearray()
    while pos < len(data):
        length, tag = struct.unpack_from(">I4s", data, pos)
        payload = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if tag == b"IHDR":
            width, height, depth, colour = struct.unpack_from(">IIBB", payload, 0)
            assert depth == 8 and colour == 6, f"unsupported PNG format depth={depth} colour={colour}"
        elif tag == b"IDAT":
            idat += payload
        elif tag == b"IEND":
            break
    raw = zlib.decompress(bytes(idat))
    stride = width * 4
    out = bytearray()
    prev = bytearray(stride)
    pos = 0
    for _y in range(height):
        filt = raw[pos]
        row = bytearray(raw[pos + 1:pos + 1 + stride])
        pos += 1 + stride
        for x in range(stride):
            left = row[x - 4] if x >= 4 else 0
            up = prev[x]
            ul = prev[x - 4] if x >= 4 else 0
            if filt == 0:
                pass
            elif filt == 1:
                row[x] = (row[x] + left) & 0xFF
            elif filt == 2:
                row[x] = (row[x] + up) & 0xFF
            elif filt == 3:
                row[x] = (row[x] + (left + up) // 2) & 0xFF
            elif filt == 4:
                p = left + up - ul
                pa, pb, pc = abs(p - left), abs(p - up), abs(p - ul)
                row[x] = (row[x] + (left if pa <= pb and pa <= pc else up if pb <= pc else ul)) & 0xFF
            else:
                raise AssertionError(f"unknown PNG filter {filt}")
        out += row
        prev = row
    return width, height, bytes(out)


def reference_artwork(directory):
    out_root = directory / "hicolor"
    subprocess.run([sys.executable, str(PREVIEW / "packaging/ico-extract.py"),
                    str(PREVIEW / "branding/kuspad.ico"), str(out_root)], check=True)
    refs = {}
    for size in SIZES:
        data = (out_root / f"{size}x{size}/apps/notepad-plus-plus.png").read_bytes()
        w, h, pixels = decode_png(data)
        assert (w, h) == (size, size), f"reference {size} is {w}x{h}"
        refs[size] = pixels
    return refs


def run_probe(probe, directory):
    dump = directory / "dump"
    dump.mkdir()
    env = dict(os.environ,
               QT_QPA_PLATFORM="offscreen", QT_QPA_PLATFORMTHEME="generic",
               XDG_CONFIG_HOME=str(directory), XDG_CACHE_HOME=str(directory), XDG_DATA_HOME=str(directory),
               TMPDIR=str(directory), NPP_ICON_DUMP_DIR=str(dump),
               LD_PRELOAD=str(probe), LD_LIBRARY_PATH=str(directory))
    for var in ("DISPLAY", "WAYLAND_DISPLAY", "XAUTHORITY", "SESSION_MANAGER",
                "DBUS_SESSION_BUS_ADDRESS", "DBUS_STARTER_ADDRESS", "DBUS_STARTER_BUS_TYPE"):
        env.pop(var, None)
    result = subprocess.run([str(PREVIEW / "work/npp-linux-preview"), "-nosession"],
                            env=env, cwd=directory, capture_output=True, timeout=40)
    assert result.returncode == 0, f"application exit status {result.returncode}: {result.stderr.decode()[-300:]}"
    frames = {}
    for size in SIZES:
        path = dump / f"{size}.rgba"
        assert path.exists(), f"window icon slot {size} missing"
        frames[size] = path.read_bytes()
    return frames


def compare(refs, frames):
    worst = {}
    for size in SIZES:
        ref, got = refs[size], frames[size]
        assert len(ref) == len(got), f"slot {size}: byte count {len(got)} != reference {len(ref)}"
        alpha_bad = colour_bad = max_diff = 0
        for i in range(0, len(ref), 4):
            if ref[i + 3] != got[i + 3]:
                alpha_bad += 1
            # Colour channels of a FULLY TRANSPARENT pixel are invisible and
            # meaningless: Qt premultiplies internally, so a (255,255,255,0)
            # reference pixel legitimately reads back as (0,0,0,0). Compare
            # colours only where alpha > 0 — the premultiply round trip keeps
            # those within a unit of rounding noise.
            if ref[i + 3] == 0:
                continue
            for c in range(3):
                diff = abs(ref[i + c] - got[i + c])
                max_diff = max(max_diff, diff)
                if diff > COLOUR_TOLERANCE:
                    colour_bad += 1
        total = len(ref) // 4
        opaque = sum(1 for i in range(0, len(ref), 4) if ref[i + 3] > 0)
        assert opaque > 0, f"slot {size}: reference layer is 100% transparent — broken artwork, not a match"
        assert alpha_bad == 0, f"slot {size}: {alpha_bad}/{total} pixels have wrong alpha"
        assert colour_bad == 0, (f"slot {size}: {colour_bad}/{total} pixels differ beyond ±{COLOUR_TOLERANCE} "
                                 f"(max diff {max_diff}) — window icon is not the approved artwork")
        worst[size] = max_diff
    return worst


def main():
    with tempfile.TemporaryDirectory(prefix="appicon-test-", dir=PREVIEW / "work" / "tmp" if (PREVIEW / "work" / "tmp").is_dir() else None) as tmp:
        directory = Path(tmp)
        probe = compile_probe(directory)
        refs = reference_artwork(directory)
        frames = run_probe(probe, directory)
        worst = compare(refs, frames)
        detail = ", ".join(f"{s}px maxΔ{worst[s]}" for s in SIZES)
        print(f"PASS app-icon: effective window icon equals the six packaging PNGs of branding/kuspad.ico in every slot ({detail})")


if __name__ == "__main__":
    main()
