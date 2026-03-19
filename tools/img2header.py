#!/usr/bin/env python3
"""
Convert a TGA image file to a C header with an embedded byte array.

Usage: python img2header.py input.tga output.h SYMBOL_NAME
Example: python img2header.py logo.tga src/assets/logo.h LOGO
"""

import sys
import struct

def main():
    if len(sys.argv) != 4:
        print(f"Usage: {sys.argv[0]} input.tga output.h SYMBOL_NAME")
        sys.exit(1)

    input_path, output_path, name = sys.argv[1], sys.argv[2], sys.argv[3]
    name_upper = name.upper()
    name_lower = name.lower()

    with open(input_path, "rb") as f:
        data = f.read()

    if len(data) < 18:
        print("Error: file too small to be a TGA", file=sys.stderr)
        sys.exit(1)

    # Parse TGA header for width/height
    id_len, cmap_type, img_type = struct.unpack_from("BBB", data, 0)
    width, height, depth = struct.unpack_from("<HHB", data, 12)

    if cmap_type != 0 or img_type not in (2, 10) or depth not in (24, 32):
        print(f"Warning: unusual TGA format (type={img_type}, depth={depth})", file=sys.stderr)

    guard = f"{name_upper}_TGA_H"

    with open(output_path, "w") as f:
        f.write(f"/* Auto-generated from {input_path.split('/')[-1].split(chr(92))[-1]} */\n")
        f.write(f"#ifndef {guard}\n")
        f.write(f"#define {guard}\n\n")
        f.write(f"#define {name_upper}_W {width}\n")
        f.write(f"#define {name_upper}_H {height}\n\n")
        f.write(f"static const unsigned char {name_lower}_tga[] = {{\n")

        for i in range(0, len(data), 16):
            chunk = data[i:i+16]
            hex_vals = ", ".join(f"0x{b:02X}" for b in chunk)
            f.write(f"    {hex_vals},\n")

        f.write(f"}};\n\n")
        f.write(f"#endif\n")

    print(f"Generated {output_path}: {name_upper} ({width}x{height}, {len(data)} bytes)")

if __name__ == "__main__":
    main()
