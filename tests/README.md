# New UI storage tests

Run from the repository root with Python 3 and a host C compiler. No console SDK,
BIOS, Swiss binary or physical storage is needed.

```sh
python3 tests/run.py
CC=clang SANITIZE=1 python3 tests/run.py
```

The runner compiles the working tree into a temporary directory. It includes the
real FatFs and disk dispatch code, and extracts the loader and IPL routines from
translation units that also contain PowerPC-specific code. If a source boundary
moves, update the corresponding marker in `run.py`. Test doubles supply hardware
registers, time, DMA, mount results, game-ID calls and the Swiss handoff. The
clock is simulated. Each executable also has a ten-second wall-clock limit.

## GameCube memory budgets

The standard run checks exact fits, overruns, pixel stride and 1 KiB alignment
with synthetic addresses. To measure a particular build, run the following in
the project toolchain image after building from `entry/`. CI runs this check
before packaging. The ELF reader uses the existing dependency in
`patches/scripts/requirements.txt`.

```sh
python3 tests/run.py --build .
```

Pass a separate build root in place of `.` if needed. Use a clean build of the
same source revision. The check reads the embedded patch ELF and video modes
from `cubeboot/cubeboot.elf` and verifies that `entry/entry.elf` contains the
matching compressed `cubeboot/cubeboot.dol`. It fails on these limits:

- The IPL pools and sector cache must fit the 4 MiB NOLOAD region at `0x80100000`.
- IPL code, data, alignment padding and one framebuffer must fit the 1 MiB
  region at `0x81600000` in every selected video mode. PAL uses 640 × 528 pixels.
- The loader image, BSS and reserved stacks must leave the arena below BS2
  at `0x81300000`.
- The entry stub and decompressed DOL must fit below `0x817C0000`.

Each figure measures a separate region or boot phase. Free space cannot be
summed across phases. These checks cover static placement and reservations.
Peak heap use and stack depth during actual gameplay still require hardware testing.

## Coverage of the [PR #14 test plan](https://github.com/DarthMotzkus/cubiboot-new-ui/pull/14#pullrequestreview-6413524932)

| Cases | Host assertions | Still requires hardware |
| --- | --- | --- |
| A1–A4 | FatFs IDs, SD/ODE dispatch, native FlippyDrive route, IPL mount, header strings, Swiss path and IGR arguments | Cold boot, displayed header, drive latency, game launch and return |
| A5 | Config on a drive avoids MMCE probes. A rejected device ID fails initialization. | Real card in A and B with each drive, intact saves in the IPL |
| B1–B3 | ODE and FlippyDrive win with their own config and with no config. Explicit order can select MMCE. | Actual devices together, no hang |
| B4–B5 | SD2SP2 priority, two game IDs and titles, disabled selection, failed probe and missing ready interrupt | FlipperMCE and MemCard PRO GC image switching and game boot |
| C1 | Ten independent initializations per slot, simulated 301 ms debounce, invalid device, old protocol and timeout | Ten real cold boots per slot |
| C2 | Swiss receives the selected MMCE path and the appropriate IGR option | Official Swiss release with MMCE game boot, game launch and return |
| C3 | No Swiss config creation on either MMCE slot, normal creation on existing routes | First boot from a fresh microSD |
| C4 | Temporary removal between sectors resumes at the next LBA, busy card and lock waits terminate | Switching images while the menu loads banners |
| C5 | Removal before ready and during transfer returns an error and releases the lock | Pulling a physical card with the menu open |

The 16,384 routing combinations cover every pair of seven-bit presence and
config masks, including unavailable devices. They exercise selection logic,
not the physical feasibility of each combination.

For the hardware report, run each applicable setup on PAL and NTSC-U. Record
case ID, region, IPL revision, storage device and slot, device firmware, Swiss
version, result and observations. Keep host results separate from console passes.
