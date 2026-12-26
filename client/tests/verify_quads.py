"""Optional offline validation against the Win64 data/anim archive directory.
Only counts, never assets or filenames, are written. This checks representative
XYUV byte sequences and does not infer actual GPU uploads from archive sizes.
"""
import argparse, ctypes as ct, json, zipfile
from pathlib import Path

def verify(archive,lib):
    exact=lib.verify_quads
    exact.argtypes=[ct.c_char_p,ct.c_size_t]
    exact.restype=ct.c_int
    totals=dict(scanned=0,builds=0,streams=0,logical_bytes=0,packed_bytes=0,raw_bytes=0,roundtrip_errors=0)
    for path in sorted(archive.glob('*.zip')):
        totals["scanned"]+=1
        with zipfile.ZipFile(path) as z:
            if 'build.bin' not in z.namelist(): continue
            b=z.read('build.bin')
        if b[:8]!=b'BILD\x06\0\0\0':continue
        totals["builds"]+=1
        def word(i):return int.from_bytes(b[i:i+4],"little")
        pos=20+word(16)
        k=word(pos)
        if k>16384 or pos+4>len(b):continue
        pos+=4
        for _ in range(k):pos+=4+word(pos)
        pos+=8*word(8)+32*word(12)
        n=word(pos)
        pos+=4
        if n<1 or pos+24*n>len(b):continue
        data=b"".join(b[i:i+8]+b[i+12:i+20] for i in range(pos,pos+n*24,24))
        totals["streams"]+=1
        totals["logical_bytes"]+=len(data)
        same=exact(data,len(data))
        if same<0:totals["roundtrip_errors"]+=1
        if same==0:totals["raw_bytes"]+=len(data)
        if same==1:totals["packed_bytes"]+=len(data)//96*64
    if not totals["streams"] or totals["roundtrip_errors"]:raise ValueError(totals)
    return totals

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--dir",required=True,type=Path)
    p.add_argument("--library",type=Path,required=True)
    a=p.parse_args()
    print(json.dumps(verify(a.dir,ct.CDLL(str(a.library.resolve())))))
