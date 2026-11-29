"""Inspect Mach-O import library ordinals before packaging an iOS tweak."""
import argparse
import json
from pathlib import Path
import struct

OBJC_PREFIXES = ("_objc_", "__objc_", "_class_", "_object_", "_method_", "_sel_", "_protocol_")

def inspect_imports(data):
    if data[:4] != b"\xcf\xfa\xed\xfe":
        raise ValueError("Expected a thin little-endian 64-bit Mach-O")
    _, cpu, _, filetype, count, size, flags, _ = struct.unpack_from("<8I", data)
    if cpu != 0x100000c or filetype != 6:
        raise ValueError("Expected an arm64 dynamic library")
    libraries = []
    symtab = None
    offset = 32
    for _ in range(count):
        command, length = struct.unpack_from("<II", data, offset)
        if length < 8 or offset + length > 32 + size:
            raise ValueError("Invalid Mach-O load command")
        if command in (0xc, 0x80000018, 0x8000001f, 0x80000023):
            name_offset = struct.unpack_from("<I", data, offset + 8)[0]
            libraries.append(data[offset + name_offset:offset + length].split(b"\0", 1)[0].decode())
        elif command == 2:
            symtab = struct.unpack_from("<4I", data, offset + 8)
        offset += length
    if not symtab:
        raise ValueError("No symbol table")
    symbol_offset, symbol_count, string_offset, string_size = symtab
    strings = data[string_offset:string_offset + string_size]
    imports = {}
    for index in range(symbol_count):
        name_index, kind, section, description, value = struct.unpack_from("<IBBHQ", data, symbol_offset + index * 16)
        if kind & 0xe0 or (kind & 0x0e) != 0 or not kind & 1:
            continue
        name = strings[name_index:].split(b"\0", 1)[0].decode()
        ordinal = (description >> 8) & 255
        if not 1 <= ordinal <= len(libraries):
            raise ValueError(f"Non-specific import ordinal for {name}: {ordinal}")
        imports[name] = libraries[ordinal - 1]
    return {"libraries": libraries, "imports": imports}

def audit(report):
    errors = []
    for symbol, library in report["imports"].items():
        if "Unwind_" in symbol or symbol in ("_memcpy", "_memset", "_memmove", "___stack_chk_fail", "___stack_chk_guard"):
            if not any(name in library for name in ("libSystem.B.dylib", "libunwind.dylib")):
                errors.append(f"{symbol} incorrectly bound to {library}")
        if symbol.startswith(OBJC_PREFIXES) or symbol == "___objc_personality_v0":
            if "libobjc.A.dylib" not in library:
                errors.append(f"{symbol} incorrectly bound to {library}")
    if errors:
        raise ValueError("\n".join(errors))
    return report

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("dylib")
    parser.add_argument("--out")
    args = parser.parse_args()
    report = audit(inspect_imports(Path(args.dylib).read_bytes()))
    payload = json.dumps(report, indent=2)
    if args.out:
        Path(args.out).write_text(payload + "\n")
    print(payload)
