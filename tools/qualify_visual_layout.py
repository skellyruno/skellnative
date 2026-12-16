"""Create a deterministic layout qualification fixture from a pinned generic pack.

Test only: no user source, no DSP rewriting, no kit capability declaration.
"""
import struct
import sys
import zlib
from pathlib import Path


def fixture(pack):
    if (not 220 <= len(pack) <= 820 or pack[:8] != b'SKFGPK01'
            or struct.unpack_from('<I',pack,8)[0] != len(pack)
            or zlib.crc32(pack[:-4]) != struct.unpack_from('<I',pack,len(pack)-4)[0]):
        raise ValueError('Expected valid generic graph envelope')
    modules=struct.unpack_from('<I',pack,12)[0]
    if not 1 <= modules <= 6 or len(pack)!=100+120*modules:
        raise ValueError('Unexpected module count')
    ids=[]
    for i in range(modules):
        offset=96+120*i
        kind,count=struct.unpack_from('<II',pack,offset)
        if kind>=3 or count!=(3,4,1)[kind]:
            raise ValueError('Unexpected module contract')
        ids.extend(struct.unpack_from('<'+'I'*count,pack,offset+8))
    if len(ids)!=8 or len(set(ids))!=len(ids) or not all(ids):
        raise ValueError('Expected the eight distinct reference-a parameters')
    if not any(pack[16:32]):raise ValueError('Invalid product identity')
    result=bytearray(struct.pack('<8sHHHH32s16s',b'SKFGUI01',760,440,9,0,pack[64:96],pack[16:32]))
    def record(kind,param,x,y,w,h,caption):
        text=caption.encode('utf-16-le')
        result.extend(struct.pack('<BBHIHHHH192s',kind,0,len(text)//2,param,x,y,w,h,text))
    record(3,0,32,12,696,36,'R14 NATIVE LAYOUT TEST')
    for i,param in enumerate(ids):
        slot=7-i
        record(1+i%2,param,32+176*(slot%4),64+160*(slot//4),144,128,f'Parameter {i+1}')
    result.extend(struct.pack('<I',zlib.crc32(result)))
    return bytes(result)


if __name__=='__main__':
    with Path(sys.argv[1]).open('rb') as stream:
        data=fixture(stream.read(821))
    with Path(sys.argv[2]).open('xb') as stream:
        stream.write(data)
