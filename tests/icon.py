import struct
from pathlib import Path
src=Path('native/branding/KR4V3R-Studio.ico').read_bytes()
assert struct.unpack_from('<HHH',src)==(0,1,10)
sizes=set()
for i in range(10):
    w,h,_,_,planes,bits,length,offset=struct.unpack_from('<BBBBHHII',src,6+i*16)
    assert w==h and offset+length<=len(src)
    sizes.add(w or 256)
    if w==0:
        png=src[offset:offset+length]
        assert png.startswith(b'\x89PNG')
assert sizes=={16,20,24,32,40,48,64,96,128,256}
for exe in ('package/bin/64bit/KR4V3R-Studio.exe','installer/KR4V3R-Studio-Setup-x64.exe'):
    assert png in Path(exe).read_bytes(),exe
    print('Studio icon embedded:',exe)
