"""Compile the New UI storage tests on the host, without a GameCube SDK."""
import argparse
import os
import sys
from pathlib import Path
import subprocess
import tempfile

TESTS = Path(__file__).resolve().parent
ROOT = TESTS.parent
EMU = ROOT / "cubeboot/source/emu"
IPL = ROOT / "patches/source"


def fragment(path, start, end=None):
    """Include actual C source, failing loudly if a boundary moves."""
    text = path.read_text()
    first = text.index(start)
    last = text.index(end, first + len(start)) if end else len(text)
    line = text.count("\n", 0, first) + 1
    return f'#line {line} "{path.relative_to(ROOT)}"\n' + text[first:last] + "\n"


def prepare(out):
    # The loader and menu normally pull in PowerPC-only headers and assembly.
    # Compile their storage functions against the host doubles instead.
    (out / "mount.inc").write_text(fragment(
        EMU / "flippy_emu.c", "static FATFS fs;", "static FIL file;"))
    (out / "header.inc").write_text(fragment(
        IPL / "menu.c", "static const char *device_header_names[]", "// --- info box"))
    (out / "swiss.inc").write_text(fragment(
        EMU / "loader.c", "void chainload_swiss_game(", "/*void chainload_boot_game"))
    (out / "config.inc").write_text(fragment(
        EMU.parent / "main.c", "    set_sram_swiss(true);", "//// fun stuff"))
    (out / "gameid.inc").write_text(fragment(
        IPL / "gameid.c", "__attribute_reloc__ OSMessageQueue"))

    driver = EMU / "mmce.c"
    # Replace only the memory-mapped register address, delay and IPL DMA primitive.
    # All polling, locking, commands, retry and reconnect logic is production C.
    (out / "mmce.inc").write_text(
        fragment(driver, "#ifdef IPL_CODE\nextern s32", "#else\nstatic volatile u32") +
        "#endif\n" +
        fragment(driver, "#define MMCE_LOCK_TIMEOUT_MS", "static void wait_settle(") +
        fragment(driver, "#ifdef IPL_CODE\nstatic bool mmce_native", "static bool mmce_read_sector(") +
        "#define mmce_read_sector mock_dma\n" +
        fragment(driver, "static bool mmce_write("))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, metavar="ROOT",
                        help="also check the linked GameCube images under ROOT")
    args = parser.parse_args()
    subprocess.run([sys.executable, str(TESTS / "memory.py")], check=True)
    if args.build:
        from memory import check_build
        check_build(args.build)
    else:
        print("Linked RAM usage unchecked. Pass --build . after a clean build.", flush=True)

    cc = [os.environ.get("CC", "cc"), "-std=gnu11", "-O1", "-g", "-Wall",
          "-Werror=implicit-function-declaration", "-I", str(TESTS), "-I", str(EMU)]
    if os.environ.get("SANITIZE") == "1":
        cc += ["-fsanitize=address,undefined", "-fno-sanitize-recover=all"]
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp)
        prepare(out)
        for name, source, flags in [
            ("routes", "routes", []),
            ("ipl_mount", "routes", ["-DIPL_CODE"]),
            ("disk", "disk", [str(EMU / "ffs/ffunicode.c")]),
            ("gameid", "gameid", []),
            ("loader", "mmce", []),
            ("menu", "mmce", ["-DIPL_CODE"]),
        ]:
            exe = out / name
            subprocess.run(cc + ["-I", tmp, str(TESTS / (source + ".c")), *flags,
                                 "-o", str(exe)], check=True)
            if name == "ipl_mount":
                for index in range(7):
                    subprocess.run([exe, str(index)], check=True, timeout=10)
                print("A1-A4 B1-B3 C1: IPL mounted only the selected device on all seven routes", flush=True)
            else:
                subprocess.run([exe], check=True, timeout=10)


if __name__ == "__main__":
    main()
