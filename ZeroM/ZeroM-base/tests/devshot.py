"""Compare the actual developer capture codec with an independent reader."""
from pathlib import Path
import random
import subprocess
import sys
from PIL import Image

def check(exe, w, h, pixels, half):
    src = exe.with_suffix('.rgba')
    dst = exe.with_suffix('.qoi')
    src.write_bytes(pixels)
    subprocess.run([str(exe),str(w),str(h),str(int(half)),str(src),str(dst)],check=True)
    if half:
        def channel(i):
            return (pixels[i]+pixels[i+4]+pixels[i+w*4]+pixels[i+w*4+4]+2)//4
        expected = bytes(channel((2*y*w + 2*x)*4+c)
                         for y in range(h//2) for x in range(w//2) for c in range(3))
    else:
        expected = Image.frombytes('RGBA',(w,h),pixels).convert('RGB').tobytes()
    with Image.open(dst) as frame:
        assert frame.size == ((w//2,h//2) if half else (w,h))
        assert expected == frame.convert('RGB').tobytes()
    return dst.stat().st_size

def main(exe):
    if Image.registered_extensions().get('.qoi') != 'QOI':
        print('SKIP  capture checks need Pillow with QOI support. Tooling will use BMP.')
        return
    rng = random.Random(2603)
    cases = 0
    for run in (1,2,61,62,63,124,125,255):
        pixels = b'\0\0\0\xff'*run + b'\x7f\x80\x81\x12'*run + b'\0\0\0\0'*run
        check(exe,3*run,1,pixels,False)
        cases += 1
    for w,h in ((2,2),(7,13),(360,204),(720,408),(960,544)):
        noisy = rng.randbytes(w*h*4)
        ramp = bytes((i//4+c)%256 if c!=3 else rng.randrange(256)
                     for i in range(w*h) for c in range(4))
        for pixels in (noisy,ramp):
            for half in (False, True):
                check(exe,w,h,pixels,half)
                cases += 1
    print(f'PASS  {cases} lossless device capture cases, opaque RGB, 2x2 averages, odd widths, 720x408 and 960x544')

if __name__ == '__main__':
    main(Path(sys.argv[1]))
