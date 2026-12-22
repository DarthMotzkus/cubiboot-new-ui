"""Static GameCube RAM budgets, checked against the linked PowerPC images."""
import gzip
from io import BytesIO
from pathlib import Path
import re
import struct
import unittest

# patches/linker/link.ld, cubeboot/source/main.c and entry/source/main.c.
LOWMEM = 0x80100000
LOWMEM_END = LOWMEM + 4 * 1024 * 1024
BS2 = 0x81300000
PATCHES = 0x81600000
PATCHES_END = PATCHES + 1024 * 1024
DECOMPRESS_END = 0x817C0000


def remaining(name, start, end, limit):
    if end < start or end > limit:
        raise ValueError(f"{name} ends at {end:#010x}, outside {start:#010x}..{limit:#010x}")
    return limit - end


def framebuffer(patch_end, width, height):
    # ROUND_UP_1K in helpers.h always advances, including for aligned input.
    start = (patch_end + 1024) & ~1023
    # libogc2 VIDEO_GetFrameBufferSize pads width to 16 pixels, 2 bytes each.
    return start + ((width + 15) & ~15) * height * 2


class BudgetTests(unittest.TestCase):
    def test_alignment_and_stride(self):
        self.assertEqual(framebuffer(PATCHES, 641, 1), PATCHES + 1024 + 656 * 2)
        self.assertEqual(framebuffer(PATCHES + 1023, 640, 1), PATCHES + 1024 + 1280)

    def test_pal_boundary(self):
        # Last possible PAL XFB start. One extra patch byte costs a full KiB.
        last = PATCHES_END - 640 * 528 * 2
        self.assertEqual(framebuffer(last - 1, 640, 528), PATCHES_END)
        self.assertLess(framebuffer(last, 640, 480), PATCHES_END)
        with self.assertRaises(ValueError):
            remaining("PAL", PATCHES, framebuffer(last, 640, 528), PATCHES_END)

    def test_region_limits(self):
        for start, limit in [(LOWMEM, LOWMEM_END), (PATCHES, PATCHES_END),
                             (0x80003100, BS2), (BS2, DECOMPRESS_END)]:
            with self.subTest(limit=hex(limit)):
                self.assertEqual(remaining("exact fit", start, limit, limit), 0)
                for end in (start - 1, limit + 1):
                    with self.assertRaises(ValueError):
                        remaining("overflow", start, end, limit)


def symbol(elf, name):
    symbols = elf.get_section_by_name(".symtab").get_symbol_by_name(name)
    if not symbols or len(symbols) != 1:
        raise ValueError(f"Expected one linked symbol named {name}")
    return symbols[0]


def address(elf, name):
    return symbol(elf, name)["st_value"]


def contents(elf, name, size=None):
    sym = symbol(elf, name)
    section = elf.get_section(sym["st_shndx"])
    offset = sym["st_value"] - section["sh_addr"]
    if size is None:
        size = address(elf, name + "_end") - sym["st_value"]
    if offset < 0 or size <= 0 or offset + size > section["sh_size"]:
        raise ValueError(f"Invalid linked extent for {name}")
    return section.data()[offset:offset + size]


def check_build(root):
    try:
        from elftools.elf.elffile import ELFFile
    except ImportError:
        raise SystemExit("Install patches/scripts/requirements.txt to check linked images")

    def report(name, start, end, limit):
        free = remaining(name, start, end, limit)
        print(f"{name}: {end - start:,} bytes used, {free:,} bytes free", flush=True)

    # Read the actual embedded patch ELF, including NOLOAD reservations. A separate
    # patches.elf in the build tree can be stale or have different stripped sections.
    root = Path(root)
    loader = ELFFile(BytesIO((root / "cubeboot/cubeboot.elf").read_bytes()))
    menu = ELFFile(BytesIO(contents(loader, "patches_elf")))
    entry = ELFFile(BytesIO((root / "entry/entry.elf").read_bytes()))
    dol = (root / "cubeboot/cubeboot.dol").read_bytes()
    if gzip.decompress(contents(entry, "cubeboot_gz")) != dol:
        raise ValueError("entry.elf embeds a different cubeboot.dol. Rebuild from entry/.")

    low = menu.get_section_by_name(".data_lowmem")
    if low["sh_addr"] != LOWMEM or low["sh_type"] != "SHT_NOBITS":
        raise ValueError("Expected the IPL pools and cache in NOLOAD low memory")
    report("IPL low memory", LOWMEM, low["sh_addr"] + low["sh_size"], LOWMEM_END)
    end = address(menu, "_patches_end")
    remaining("IPL patches", PATCHES, end, PATCHES_END)
    for section in menu.iter_sections():
        addr, size = section["sh_addr"], section["sh_size"]
        if section["sh_flags"] & 2 and size and addr >= PATCHES and addr + size > end:
            raise ValueError(f"{section.name} extends beyond _patches_end")

    source = (Path(__file__).resolve().parents[1] / "cubeboot/source/main.c").read_text()
    modes = re.findall(r"^\s*rmode\s*=\s*&(TV\w+);", source, re.MULTILINE)
    if not {"TVPal528IntDf", "TVNtsc480IntDf"}.issubset(modes):
        raise ValueError("Review framebuffer coverage after a video mode change")
    for mode in modes:
        # GXRModeObj starts with viTVMode, fbWidth, efbHeight and xfbHeight.
        width, height = struct.unpack_from(">4xH2xH", contents(loader, mode, 10))
        if not width or not height:
            raise ValueError(f"Invalid framebuffer dimensions for {mode}")
        report(f"IPL + {mode} XFB", PATCHES, framebuffer(end, width, height), PATCHES_END)

    # Loader and IPL reuse low memory at different times. Never add their totals.
    ceiling, = struct.unpack(">I", contents(loader, "__myArena1Hi", 4))
    if ceiling != BS2 or address(entry, "_start") != BS2:
        raise ValueError("Loader arena and entry placement disagree with the BS2 boundary")
    report("Loader including BSS and stacks", 0x80003100, address(loader, "__Arena1Lo"), ceiling)
    report("Entry + uncompressed DOL", BS2, address(entry, "_end") + len(dol), DECOMPRESS_END)


if __name__ == "__main__":
    unittest.main()
