#!/usr/bin/env python3
"""Check ARM absolute relocation coverage in a VitaSDK VELF.

Usage: python tools/check_velf.py buildB.elf buildB.velf
       python tools/check_velf.py ~/zerom-builds/zerom/ZeroM

Use the unstripped link output as input, before vita-elf-create. A section
anchor can point outside its segment even if all final stores are in bounds.
Checking the linked address alone misses dropped MOVW / MOVT fixups.
"""
import argparse
from pathlib import Path
import struct
import sys

PT_SCE_RELA = 0x60000000
SHT_REL = 9
SHF_ALLOC = 2
ARM_ABSOLUTE = {
    2: "ABS32", 43: "MOVW_ABS_NC", 44: "MOVT_ABS",
    47: "THM_MOVW_ABS_NC", 48: "THM_MOVT_ABS",
}


def read_arm(path):
    data = Path(path).read_bytes()
    if data[:6] != b"\x7fELF\x01\x01" or struct.unpack_from("<H", data, 18)[0] != 40:
        raise ValueError(f"{path} is not a little-endian ARM ELF32")
    return data


def absolute_sites(elf):
    """Yield each loaded instruction or data word and its relocation."""
    shoff = struct.unpack_from("<I", elf, 32)[0]
    stride, count = struct.unpack_from("<HH", elf, 46)
    if stride != 40 or not count:
        raise ValueError("link output needs its original ELF section table")
    sections = [struct.unpack_from("<10I", elf, shoff + i * stride) for i in range(count)]
    for section in sections:
        if section[1] != SHT_REL or not sections[section[7]][2] & SHF_ALLOC:
            continue
        if section[9] != 8:
            raise ValueError("unexpected ELF32 REL entry size")
        symbols = sections[section[6]]
        strings = sections[symbols[6]]
        for i in range(section[4], section[4] + section[5], 8):
            site, info = struct.unpack_from("<II", elf, i)
            kind = info & 255
            if kind not in ARM_ABSOLUTE:
                continue
            index = info >> 8
            sym = symbols[4] + index * symbols[9]
            nameoff, value = struct.unpack_from("<II", elf, sym)
            start = strings[4] + nameoff
            name = elf[start:elf.index(b"\0", start)].decode("utf-8", errors="replace")
            yield site, kind, name or f"symbol {index}", value


def emitted_sites(velf):
    """Read the long 12-byte SCE records used by this VitaSDK toolchain."""
    phoff = struct.unpack_from("<I", velf, 28)[0]
    stride, count = struct.unpack_from("<HH", velf, 42)
    if stride != 32 or not count:
        raise ValueError("missing VELF program headers")
    phdrs = [struct.unpack_from("<8I", velf, phoff + i * stride) for i in range(count)]
    for segment in phdrs:
        if segment[0] != PT_SCE_RELA:
            continue
        if segment[4] % 12:
            raise ValueError("unsupported SCE relocation encoding")
        for i in range(segment[1], segment[1] + segment[4], 12):
            flags, _, offset = struct.unpack_from("<III", velf, i)
            if flags & 15:
                raise ValueError(f"unsupported SCE relocation format at 0x{i:x}")
            kind = (flags >> 8) & 255
            dest = (flags >> 16) & 15
            if dest >= count or phdrs[dest][0] != 1:
                raise ValueError(f"invalid SCE destination segment {dest}")
            yield phdrs[dest][2] + offset, kind


def audit(linked, packed):
    emitted = set(emitted_sites(read_arm(packed)))
    refs = list(absolute_sites(read_arm(linked)))
    if not refs:
        raise ValueError("no absolute relocation sites found, check -Wl,-q and unstripped link output")
    missing = [r for r in refs if (r[0], r[1]) not in emitted]
    return len(refs), missing


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("elf", type=Path)
    parser.add_argument("velf", nargs="?", type=Path)
    args = parser.parse_args()
    try:
        total, missing = audit(args.elf, args.velf or Path(str(args.elf) + ".velf"))
    except (OSError, ValueError, IndexError, struct.error) as exc:
        print(f"ERROR  {args.elf.name}  {exc}", file=sys.stderr)
        return 2
    status = "FAIL" if missing else "PASS"
    print(f"{status}  {args.elf.name}  {total - len(missing)}/{total} absolute relocations")
    for site, kind, name, value in missing[:16]:
        print(f"  missing 0x{site:08x} {ARM_ABSOLUTE[kind]} {name} (symbol 0x{value:08x})")
    if len(missing) > 16:
        print(f"  and {len(missing) - 16} more")
    return int(bool(missing))


if __name__ == "__main__":
    raise SystemExit(main())
