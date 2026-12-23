#!/usr/bin/env python3
"""Embed the prepared RGBA images into the executable."""
from pathlib import Path
import sys

names = ('buddy', 'tub-back', 'tub-front')
with open(sys.argv[1], 'w') as output:
    for name in names:
        data = Path('assets', name + '.png').read_bytes()
        output.write(f'static const unsigned char {name.replace("-", "_")}_png[] = {{\n')
        for offset in range(0, len(data), 16):
            output.write('    ' + ', '.join(f'0x{byte:02x}' for byte in data[offset:offset+16]) + ',\n')
        output.write('};\n')
