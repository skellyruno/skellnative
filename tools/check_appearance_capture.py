"""Check actual uncompressed 32-bit/24-bit BMP, not a mockup."""
import struct,sys
from pathlib import Path
p=Path(sys.argv[1]);b=p.read_bytes()
if len(b)<54 or b[:2]!=b'BM':raise ValueError('Expected real BMP capture')
off=struct.unpack_from('<I',b,10)[0];w,h=struct.unpack_from('<ii',b,18);planes,bpp,compression=struct.unpack_from('<HHI',b,26)
if not (w==760 and abs(h)==440 and planes==1 and bpp in (24,32) and compression==0):raise ValueError('Unexpected native capture dimensions or format')
stride=((w*bpp+31)//32)*4
if off+stride*abs(h)>len(b):raise ValueError('Truncated capture')
expected=bytes.fromhex('d6e3e7') # BGR Bone Porcelain
def pixel(x,y):
    row=abs(h)-1-y if h>0 else y;i=off+row*stride+x*(bpp//8);return b[i:i+3]
for x,y in [(20,120),(20,300),(380,420),(740,120)]:
    if pixel(x,y)!=expected:raise ValueError('Native faceplate palette mismatch at '+str((x,y)))
print('PASS actual captured native faceplate RGB at four independent points')
