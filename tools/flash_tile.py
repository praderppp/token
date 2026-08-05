#!/usr/bin/env python3
"""Flash a tile image with its ID patched in, using a J-Link probe.

Every tile runs one identical build; only a single byte differs. Rather than
building once per tile, this patches the `.tile_id` slot in a *copy* of the
image and flashes that, so the binary that was tested is the binary that ships
and the ID cannot drift from it.

The slot's address comes from the ELF symbol `_tile_id_addr` (placed by
linker/STM32C0_FLASH.ld.in) rather than being hardcoded, for the same reason
tools/monitor_boards.py resolves its symbols: hardcoded addresses go stale the
moment the firmware is relaid out.

A blank STM32C0 boots its system bootloader and stays there until a real power
cycle -- a debugger reset is not enough -- so a freshly flashed tile will not
run until you drop and restore its supply. This script says so when it finishes.

Usage:
    tools/flash_tile.py A                      # patch id 'A', flash, verify
    tools/flash_tile.py C --elf build/x.elf    # non-default build
    tools/flash_tile.py B --dry-run            # patch only, don't flash
"""

import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
DEFAULT_ELF = REPO_ROOT / "build-breadboard" / "blinky.elf"
JLINK = Path(os.environ.get("JLINK_EXE", "/usr/local/bin/JLinkExe"))
CUBECLT_ROOT = Path(os.environ.get("STM32CUBECLT_ROOT", "/opt/ST/STM32CubeCLT_1.22.0"))
NM = CUBECLT_ROOT / "GNU-tools-for-STM32" / "bin" / "arm-none-eabi-nm"
OBJCOPY = CUBECLT_ROOT / "GNU-tools-for-STM32" / "bin" / "arm-none-eabi-objcopy"

DEVICE = "STM32C011F4"
SPEED_KHZ = 100
FLASH_ORIGIN = 0x08000000

ANSI_RE = re.compile(r"\x1B\[[0-9;]*[a-zA-Z]")


def run(cmd, timeout=120, stdin=None):
    result = subprocess.run(
        [str(c) for c in cmd],
        capture_output=True,
        text=True,
        timeout=timeout,
        input=stdin,
    )
    return ANSI_RE.sub("", result.stdout + result.stderr)


def resolve_symbol(elf, symbol):
    """Look up a symbol's address in the ELF, so it survives relayouts."""
    out = run([NM, elf])
    for line in out.splitlines():
        parts = line.split()
        if len(parts) == 3 and parts[2] == symbol:
            return int(parts[0], 16)
    return None


def jlink(script, timeout=120):
    return run(
        [JLINK, "-device", DEVICE, "-if", "SWD", "-speed", str(SPEED_KHZ), "-nogui", "1"],
        timeout=timeout,
        stdin=script,
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("tile_id",
                        help="single character to burn as this tile's ID, e.g. A")
    parser.add_argument("-e", "--elf", type=Path, default=DEFAULT_ELF,
                        help=f"ELF to flash (default: {DEFAULT_ELF})")
    parser.add_argument("--dry-run", action="store_true",
                        help="patch the image but do not flash")
    args = parser.parse_args()

    if len(args.tile_id) != 1:
        sys.exit(f"tile id must be exactly one character, got {args.tile_id!r}")

    ident = ord(args.tile_id)
    # The link protocol reserves 0x7E as its start-of-frame and requires every
    # payload byte to stay below it, so an out-of-range id would be unsendable.
    if not (0x20 <= ident <= 0x7D):
        sys.exit(f"tile id must be printable ASCII in 0x20..0x7D, got {ident:#04x}")

    if not args.elf.is_file():
        sys.exit(f"no such ELF: {args.elf}  (build it first)")

    slot = resolve_symbol(args.elf, "_tile_id_addr")
    if slot is None:
        sys.exit("could not find _tile_id_addr in the ELF -- is the linker "
                 "script up to date?")

    print(f"tile id     : {args.tile_id!r} ({ident:#04x})")
    print(f"slot address: {slot:#010x}")

    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        raw = tmp / "image.bin"

        # Work in binary rather than hex: a flat image makes the patch a plain
        # byte write at a known offset, with no record framing to rebuild.
        # --gap-fill 0xff leaves the hole between .text and the id slot at the
        # erased value, so the programmer skips it instead of writing ~12 KB of
        # zeros over already-blank flash.
        out = run([OBJCOPY, "-O", "binary", "--gap-fill", "0xff", args.elf, raw])
        if not raw.is_file():
            sys.exit(f"objcopy failed:\n{out}")

        data = bytearray(raw.read_bytes())
        offset = slot - FLASH_ORIGIN
        if offset < 0 or offset >= len(data):
            sys.exit(f"slot offset {offset:#x} is outside the {len(data)}-byte "
                     "image -- the .tile_id section may not have been emitted")

        before = data[offset]
        data[offset] = ident
        patched = tmp / "patched.bin"
        patched.write_bytes(bytes(data))
        print(f"patched byte at offset {offset:#x}: {before:#04x} -> {ident:#04x}")

        if args.dry_run:
            # Alongside the ELF, not in the repo root: this is a build artifact.
            kept = args.elf.parent / f"tile_{args.tile_id}.bin"
            shutil.copy(patched, kept)
            print(f"dry run: patched image written to {kept}")
            return

        # Reset and run after programming, otherwise the core sits halted on
        # the old image and every variable read afterwards is stale.
        script = (
            f"connect\n"
            f"loadbin {patched} {FLASH_ORIGIN:#x}\n"
            f"r\n"
            f"g\n"
            f"exit\n"
        )
        out = jlink(script)
        if "Programming" not in out and "Verifying" not in out:
            sys.exit(f"flash appears not to have run:\n{out}")
        if "Error" in out or "Failed" in out:
            sys.exit(f"flash reported an error:\n{out}")
        print("flashed and verified")

        # Read the slot back off the device rather than trusting the write.
        out = jlink(f"connect\nmem8 {slot:#x} 1\nexit\n")
        match = re.search(rf"{slot:08X}\s*=\s*([0-9A-Fa-f]{{2}})", out)
        if not match:
            sys.exit(f"could not read the id back:\n{out}")
        got = int(match.group(1), 16)
        if got != ident:
            sys.exit(f"readback mismatch: wrote {ident:#04x}, read {got:#04x}")
        print(f"readback ok : {chr(got)!r} ({got:#04x})")

    print("\nNow POWER-CYCLE this tile. A part flashed from blank stays latched "
          "in the system bootloader until its supply is actually removed; a "
          "debugger reset will not clear it.")


if __name__ == "__main__":
    main()
