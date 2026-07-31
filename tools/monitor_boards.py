#!/usr/bin/env python3
"""Poll firmware variables on one or more STM32 boards simultaneously over SWD.

Reading target RAM over SWD keeps both of the STM32C011's USARTs free for the
application, unlike printing over the ST-LINK virtual COM port (which would
consume one of them).

Talking to more than one ST-LINK at a time requires ST-LINK server plus
STM32_Programmer_CLI's `shared` flag; without them the CLI only ever
enumerates a single probe and rejects the other with "Serial number not
found". This script starts the server and passes the flag for you.

Usage:
    tools/monitor_boards.py                          # auto-discover probes, watch vdda_mv
    tools/monitor_boards.py -s vdda_mv -s tx_count   # watch several symbols
    tools/monitor_boards.py -b A:066EFF... -b B:066B...   # explicit labels/serials
"""

import argparse
import os
import re
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

CUBECLT_ROOT = Path(os.environ.get("STM32CUBECLT_ROOT", "/opt/ST/STM32CubeCLT_1.22.0"))
PROG_CLI = CUBECLT_ROOT / "STM32CubeProgrammer" / "bin" / "STM32_Programmer_CLI"
GDB_SERVER = CUBECLT_ROOT / "STLink-gdb-server" / "bin" / "ST-LINK_gdbserver"
STLINK_SERVER = Path("/usr/local/bin/stlink-server")
STLINK_PORT = 7184

REPO_ROOT = Path(__file__).resolve().parent.parent
DEFAULT_ELF = REPO_ROOT / "build" / "blinky.elf"

# STM32_Programmer_CLI colorizes its output even when piped.
ANSI_RE = re.compile(r"\x1B\[[0-9;]*[a-zA-Z]")


def strip_ansi(text):
    return ANSI_RE.sub("", text)


def run(cmd, timeout=30):
    """Run a command, returning its combined output with ANSI codes stripped."""
    try:
        result = subprocess.run(
            [str(c) for c in cmd],
            capture_output=True,
            text=True,
            timeout=timeout,
        )
    except subprocess.TimeoutExpired:
        return ""
    return strip_ansi(result.stdout + result.stderr)


def ensure_stlink_server():
    """Start ST-LINK server unless it is already running.

    The server is what lets several probes be addressed at once. Starting a
    second instance is harmless (it detects the first and exits), but we skip
    it anyway to avoid noise.
    """
    already = subprocess.run(
        ["pgrep", "-f", "stlink-server"], capture_output=True
    ).returncode == 0
    if already:
        return
    if not STLINK_SERVER.exists():
        sys.exit(f"ST-LINK server not found at {STLINK_SERVER}")
    subprocess.Popen(
        [str(STLINK_SERVER), "-p", str(STLINK_PORT)],
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
        start_new_session=True,
    )
    time.sleep(3)  # let it bind the port and enumerate probes


def discover_probes():
    """Return the serial numbers of all connected ST-LINK probes.

    Uses the GDB server's `-q -t` listing rather than STM32_Programmer_CLI's
    `-l`: only the former goes through ST-LINK server, so only the former sees
    more than one probe.
    """
    out = run([GDB_SERVER, "-q", "-t", "-cp", PROG_CLI.parent], timeout=60)
    return re.findall(r"ST-LINK:(\S+)", out)


def resolve_symbol(elf, symbol):
    """Look up a symbol's address in the ELF, so it survives relayouts."""
    out = run(["arm-none-eabi-nm", str(elf)])
    for line in out.splitlines():
        parts = line.split()
        if len(parts) == 3 and parts[2] == symbol:
            return int(parts[0], 16)
    return None


def read_u32(serial, address, retries=2):
    """Read one 32-bit word from a target, retrying transient SWD failures."""
    for attempt in range(retries + 1):
        out = run(
            [
                PROG_CLI, "-c", "port=SWD", "shared",
                f"sn={serial}", "mode=HOTPLUG",
                "-r32", f"0x{address:08X}", "1",
            ]
        )
        match = re.search(rf"0x{address:08X}\s*:\s*([0-9A-Fa-f]+)", out)
        if match:
            return int(match.group(1), 16)
        if attempt < retries:
            time.sleep(0.5)
    return None


def sample_board(board, symbols):
    """Read every watched symbol from one board. Returns {symbol: value|None}."""
    return {name: read_u32(board["serial"], addr) for name, addr in symbols.items()}


def parse_board(spec):
    label, _, serial = spec.partition(":")
    if not serial:
        sys.exit(f"--board expects LABEL:SERIAL, got {spec!r}")
    return {"label": label, "serial": serial}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "-b", "--board", action="append", default=[], metavar="LABEL:SERIAL",
        help="board to watch; repeatable. Probes are auto-discovered if omitted.",
    )
    parser.add_argument(
        "-s", "--symbol", action="append", default=[], metavar="NAME",
        help="firmware variable to watch; repeatable (default: vdda_mv)",
    )
    parser.add_argument("-e", "--elf", type=Path, default=DEFAULT_ELF,
                        help=f"ELF to resolve symbols from (default: {DEFAULT_ELF})")
    parser.add_argument("-i", "--interval", type=float, default=2.0,
                        help="seconds between samples (default: 2.0)")
    parser.add_argument("-n", "--count", type=int, default=0,
                        help="number of samples, or 0 to run until interrupted")
    args = parser.parse_args()

    symbol_names = args.symbol or ["vdda_mv"]

    if not args.elf.exists():
        sys.exit(f"ELF not found: {args.elf} (build the firmware first)")

    ensure_stlink_server()

    boards = [parse_board(b) for b in args.board]
    if not boards:
        serials = discover_probes()
        if not serials:
            sys.exit("No ST-LINK probes found.")
        boards = [{"label": f"board{i}", "serial": sn} for i, sn in enumerate(serials, 1)]

    symbols = {}
    for name in symbol_names:
        address = resolve_symbol(args.elf, name)
        if address is None:
            sys.exit(f"Symbol {name!r} not found in {args.elf}")
        symbols[name] = address

    for board in boards:
        print(f"# {board['label']}: {board['serial']}", file=sys.stderr)
    for name, address in symbols.items():
        print(f"# watching {name} @ 0x{address:08X}", file=sys.stderr)

    columns = [f"{b['label']}.{s}" for b in boards for s in symbols]
    print("time      " + "  ".join(f"{c:>18}" for c in columns))

    sample = 0
    # Boards are polled in parallel so their samples line up in time; ST-LINK
    # server arbitrates the concurrent probe access.
    with ThreadPoolExecutor(max_workers=max(1, len(boards))) as pool:
        while args.count == 0 or sample < args.count:
            started = time.time()
            results = list(pool.map(lambda b: sample_board(b, symbols), boards))

            cells = []
            for values in results:
                for name in symbols:
                    value = values[name]
                    cells.append("ERR" if value is None else str(value))
            print(time.strftime("%H:%M:%S") + "  " + "  ".join(f"{c:>18}" for c in cells),
                  flush=True)

            sample += 1
            if args.count == 0 or sample < args.count:
                time.sleep(max(0.0, args.interval - (time.time() - started)))


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
