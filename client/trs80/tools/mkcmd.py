"""mkcmd.py <boot-trs80-4p dir> <program.bin> <nioclient_config.hex> <out.CMD>

Builds the LS-DOS /CMD load module: the program at 3000h (its entry) plus the fujinet-nio serial
client at D000h, the same layout nio-config's CONFIG/CMD uses."""
import os, sys

boot, binfile, hexfile, out = sys.argv[1:5]
sys.path.insert(0, os.path.abspath(boot))
from trs80.lmf import build_lmf, parse_hex  # noqa: E402

with open(binfile, "rb") as f:
    segs = {0x3000: f.read()}
if 0x3000 + len(segs[0x3000]) > 0xD000:
    sys.exit("%s overlaps the client at D000h" % binfile)
client, _ = parse_hex(hexfile)
segs.update(client)
with open(out, "wb") as f:
    f.write(build_lmf(segs, 0x3000, block=240))
print("%s: %d bytes" % (out, os.path.getsize(out)))
