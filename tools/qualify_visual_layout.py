"""Deterministic qualification fixtures for existing Instant graph families.

Only extracts bounded identity/parameter fields. Native graph parsing remains
mandatory; this is not a graph validator or a kit capability declaration.
"""
import struct
import sys
import zlib
from pathlib import Path

MAX_PACK=20100

def ids_from_pack(pack):
    if not 212<=len(pack)<=MAX_PACK or struct.unpack_from('<I',pack,8)[0]!=len(pack) or zlib.crc32(pack[:-4])!=struct.unpack_from('<I',pack,len(pack)-4)[0]:
        raise ValueError('Invalid graph envelope')
    magic=pack[:8];modules=struct.unpack_from('<I',pack,12)[0]
    if magic==b'SKFGPK01':
        if not 1<=modules<=6 or len(pack)!=100+120*modules:raise ValueError('Unexpected generic module count')
        ids=[]
        for i in range(modules):
            offset=96+120*i;kind,count=struct.unpack_from('<II',pack,offset)
            if kind>=3 or count!=(3,4,1)[kind]:raise ValueError('Unexpected module contract')
            ids.extend(struct.unpack_from('<'+'I'*count,pack,offset+8))
    elif magic==b'SKFGSG01':
        if len(pack)>1352:raise ValueError('Oversized signal graph')
        ids=list(struct.unpack_from('<4I',pack,96))
    elif magic==b'SKFGUP01':
        payload=pack[96:-4]
        if len(payload)<124 or payload[:8]!=b'SKFUP001' or zlib.crc32(payload[:-4])!=struct.unpack_from('<I',payload,len(payload)-4)[0]:raise ValueError('Invalid unified payload')
        graph_bytes,count=struct.unpack_from('<II',payload,8)
        if not 1<=modules<=4 or count!=5*modules or len(payload)!=52+12*count+graph_bytes or graph_bytes<16 or payload[16:48]!=pack[64:96]:raise ValueError('Invalid unified identity envelope')
        graph=payload[48+12*count:-4]
        if graph[:8]!=b'SKFUG001' or struct.unpack_from('<I',graph,8)[0]!=modules:raise ValueError('Invalid unified graph envelope')
        ids=[struct.unpack_from('<I',payload,48+12*i)[0] for i in range(count)]
    else:raise ValueError('Unsupported graph magic')
    if not 1<=len(ids)<=24 or len(set(ids))!=len(ids) or not all(ids) or not any(pack[16:32]) or not any(pack[64:96]):raise ValueError('Invalid parameter or product identity')
    return ids


def fixture(pack,styled=False):
    ids=ids_from_pack(pack);height=max(440,120+160*((len(ids)+3)//4))
    result=bytearray(struct.pack('<8sHHHH32s16s',b'SKFGUI02' if styled else b'SKFGUI01',760,height,len(ids)+1,0,pack[64:96],pack[16:32]))
    def record(kind,param,x,y,w,h,caption):
        text=caption.encode('utf-16-le')
        result.extend(struct.pack('<BBHIHHHH192s',kind,0,len(text)//2,param,x,y,w,h,text))
    record(3,0,32,12,696,36,'R14 NATIVE LAYOUT TEST')
    for i,param in enumerate(ids):
        slot=len(ids)-1-i
        record(1+i%2,param,32+176*(slot%4),64+160*(slot//4),144,128,f'Parameter {i+1}')
    if styled:result.extend(bytes.fromhex('e7e3d6685126222b26b7bcb0')+bytes((1,1,0,0)))\n    result.extend(struct.pack('<I',zlib.crc32(result)))
    return bytes(result)


if __name__=='__main__':
    with Path(sys.argv[1]).open('rb') as stream:
        data=fixture(stream.read(MAX_PACK+1),len(sys.argv)==4 and sys.argv[3]=='--appearance')
    with Path(sys.argv[2]).open('xb') as stream:
        stream.write(data)
