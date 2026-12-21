#!/usr/bin/env python3
# memreq.py <program.EXE> -- the memory DOS needs to load it, from the EXE header: the load image
# plus minalloc (the BSS and stack past the image), and maxalloc.
import struct, sys

with open(sys.argv[1], 'rb') as f:
    sig, last, pages, _, hdr, minalloc, maxalloc = struct.unpack('<2s6H', f.read(14))
if sig != b'MZ':
    sys.exit('memreq.py: %s: not an EXE' % sys.argv[1])
image = pages * 512 - (512 - last if last else 0) - hdr * 16
print('image %d bytes (%.1f KB) + minalloc %d paragraphs (%.1f KB) = %.1f KB; maxalloc %d paragraphs'
      % (image, image / 1024, minalloc, minalloc / 64, (image + minalloc * 16) / 1024, maxalloc))
