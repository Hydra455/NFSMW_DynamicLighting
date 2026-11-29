import argparse
import io
import mmap
import re
import struct
from pathlib import Path

import numpy as np
from PIL import Image

from ExtractWindowTextures import extract


GRIDS = {
    0xC1736AE4: (3, 3), 0xC9E68BE9: (3, 3), 0x01A6207E: (4, 4),
    0x20541DAE: (3, 5), 0xAD7883B1: (2, 2), 0xF1E13BE8: (4, 5),
    0x1C39FD13: (2, 4), 0x40DCA4DF: (2, 3), 0x0578CA2C: (2, 3),
    0x084BC823: (2, 2), 0x08A602AE: (2, 2), 0x21982071: (3, 3),
    0x21F6522C: (4, 2), 0x2BBC9947: (4, 2), 0x2C4CE5AD: (2, 2),
    0x3AE96D7E: (2, 3), 0x43D72927: (2, 2), 0x5599877B: (2, 2),
    0x5663366B: (2, 2), 0x5FD66B76: (4, 2), 0x6597CDFD: (2, 3),
    0x7661C6B5: (2, 2), 0x76A764F6: (9, 8), 0x7DF7C391: (4, 3),
    0x89C2A8DF: (3, 2), 0x97714D88: (2, 2), 0x9D22C4F5: (2, 2),
    0xA45E53EF: (3, 4), 0xACEE97E2: (2, 4), 0xB206B1A8: (4, 2),
    0xB5FE3E74: (2, 2), 0xBFB2D9B8: (4, 3), 0xC4B1D4FF: (2, 2),
    0xD1C80580: (3, 4), 0xE26779BD: (6, 9), 0xE3DD7B37: (2, 2),
    0xE82AEDD4: (1, 4),
    0x66CF6BE9:(2,1),0x584C4C5B:(2,2),0x42391342:(3,2),0xF986FA68:(3,2),0xD18CF4F9:(3,3),0x7B40F046:(3,2),
    0x3901A0F6:(8,6),0x59130AAD:(3,2),0x26928B3D:(2,1),0x149130CB:(5,1),0xF1940AF6:(5,6),0x08ADDDFF:(5,6),
    0x66447C81:(10,10),0xA4B8C4EF:(11,9),0x160645BA:(6,8),0x2C2C1D8B:(7,10),0xF5462CCF:(12,7),0x102295C0:(12,8),
    0x4D82F644:(2,2),0x11ED607F:(3,1),0xC3D4B0F3:(5,2),0x63F0D11C:(9,1),0xE5713BD6:(9,7),
    0x367CC5AD:(5,4),0x4E3C8A56:(5,4),0x29F5AD32:(5,4),0x92F23FCE:(5,4),0x55B64881:(6,6),
    0x6BE0DF89:(4,4),0xDC86DE5C:(4,2),0xF4EDEEC4:(4,1),0xA1C2D1F7:(1,5),0x609A87D5:(10,10),
    0xB53315C2:(1,2),0xB4BC94CB:(1,2),0x6963A7F8:(8,7),0x0D370FE8:(3,4),0x0F4C8BC4:(8,7),0xBA7D60A0:(6,6),
    0x328472C8:(5,1),0x87E31071:(7,1),0x6FA79B98:(7,1),0xBB066687:(7,1),0x28316AD6:(5,1),0x9DE2274A:(5,1),0x0496D5FE:(5,1),
    0x9EEB2773:(12,5),0x5D4A3E6C:(2,2),0x3C10047A:(2,2),0xAC95AEBC:(3,2),0x8970979A:(2,2),0x16403E3D:(2,2),
    0x52B9B1E1:(2,2),0xB236582C:(2,2),0x29DEC7EA:(2,3),0x0AAD3DB6:(2,1),0xA88332BE:(2,1),0x7390BFD4:(2,2),
    0xE41CF490:(4,5),0x2F829906:(3,3),0xD0DC6544:(11,12),0x343828C1:(10,5),0xC61063D7:(3,3),0x1DF8D8C5:(4,3),0x6CA59333:(4,4),0xDCE31ABE:(2,2),
}

OFFICE_GRID = {0x76A764F6, 0xE26779BD, 0xF1E13BE8, 0x20541DAE}
OFFICE_GRID.update({0x3901A0F6,0xF1940AF6,0x08ADDDFF,0x66447C81,0xA4B8C4EF,0x160645BA,0x2C2C1D8B,0xF5462CCF,0x102295C0,0xE5713BD6,0x367CC5AD,0x4E3C8A56,0x29F5AD32,0x92F23FCE,0x55B64881,0x609A87D5,0x6963A7F8,0x0D370FE8,0x0F4C8BC4,0xBA7D60A0,0x9EEB2773,0xE41CF490,0xD0DC6544,0x343828C1,0x1DF8D8C5})
BRICK_GRID={0x367CC5AD,0x4E3C8A56,0x29F5AD32,0x92F23FCE,0x55B64881,0xE41CF490,0x1DF8D8C5}
GRIDS.update({0x96D90872:(5,4),0x1A3F1452:(5,6),0xA1F38418:(3,5),0x6F8A7BBD:(3,5),0x6A6E658A:(6,3),0x62189015:(5,4),0xE2297E2F:(11,9),0xEAC1247C:(2,5),0xBD84DDF3:(4,2),0x41917F8E:(3,2),0xF0093ABA:(3,2),0x9C14944C:(5,2),0x39342F5D:(6,3),0x1759A3C1:(6,3),0x0C870617:(3,2),0x58780540:(4,5),0x245D324D:(7,4),0xE3A7E197:(7,3)})
PALETTE = np.array([(255, 205, 135), (255, 230, 185), (198, 225, 255), (255, 172, 87)], dtype=np.float32)


def dds_header(w, h, fmt, length):
    return (b'DDS ' + struct.pack('<7I11I', 124, 0x81007, h, w, length, 0, 1, *([0]*11))
            + struct.pack('<II4s5I', 32, 4, fmt.encode(), 0, 0, 0, 0, 0)
            + struct.pack('<5I', 0x1000, 0, 0, 0, 0))


def artwork(key, pixels, rects):
    w,h,fmt,hash_id = key
    original = Image.open(io.BytesIO(dds_header(w,h,fmt,len(pixels))+pixels)).convert('RGB')
    source = np.asarray(original, dtype=np.float32)/255
    luma = source @ np.array([.2126,.7152,.0722], dtype=np.float32)
    out = np.zeros((h,w,4), dtype=np.float32)
    rng = np.random.default_rng(hash_id)
    yy,xx = np.mgrid[0:h,0:w]
    for ri,(left,top,right,bottom) in enumerate(rects):
        u = (xx+.5-left*w/144)/((right-left)*w/144)
        v = (yy+.5-top*h/128)/((bottom-top)*h/128)
        cols,rows = GRIDS.get(hash_id,(1,1))
        room_color = int(rng.choice(4,p=[.47,.28,.17,.08]))
        for row in range(rows):
            for col in range(cols):
                a,b = u*cols-col,v*rows-row
                inside = (a>0)&(a<1)&(b>0)&(b<1)
                if not np.any(inside): continue
                if hash_id in OFFICE_GRID and rng.random() < .30: continue
                if len(rects)>1 and (ri+hash_id)%7==0: continue
                inset = .055 if cols>1 or rows>1 else .025
                if hash_id in BRICK_GRID: inset=.22
                edge = np.minimum(np.minimum(a,1-a),np.minimum(b,1-b))
                alpha = np.clip((edge-inset)/.065,0,1)*inside
                values = luma[inside]
                lo,hi = np.quantile(values,[.08,.88])
                detail = np.clip((luma-lo)/max(.08,hi-lo),0,1)
                curtain = .92+.08*np.cos(a*15.7)
                interior = (.52+.35*detail)*curtain*(.92+.08*np.sin(np.pi*np.clip(b,0,1)))
                if (ri+hash_id)%4==0 and hash_id not in OFFICE_GRID:
                    interior *= .84+.16*(np.cos(b*45)>-.35)
                choice = int(rng.choice(4,p=[.47,.28,.17,.08])) if hash_id in OFFICE_GRID else room_color
                tint = PALETTE[choice]
                color = np.clip(interior[...,None]*tint,0,255)
                replace = alpha > out[...,3]/255
                out[replace,:3] = color[replace]
                out[replace,3] = alpha[replace]*255
    return Image.fromarray(np.rint(out).astype(np.uint8),'RGBA')


def write_dds(path, image):
    w,h = image.size
    mips=[image]
    while mips[-1].size != (1,1):
        a,b=mips[-1].size
        mips.append(mips[-1].resize((max(1,a//2),max(1,b//2)),Image.Resampling.BOX))
    header = (b'DDS '+struct.pack('<7I11I',124,0x2100f,h,w,w*4,0,len(mips),*([0]*11))
              +struct.pack('<8I',32,0x41,0,32,0xff0000,0xff00,0xff,0xff000000)
              +struct.pack('<5I',0x401008,0,0,0,0))
    path.write_bytes(header+b''.join(m.tobytes('raw','BGRA') for m in mips))


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('stream',type=Path)
    parser.add_argument('masks',type=Path)
    parser.add_argument('output',type=Path)
    args=parser.parse_args()
    masks={}
    for line in args.masks.read_text().splitlines():
        match=re.search(r'0x([0-9A-Fa-f]+)u',line)
        if match:
            masks[int(match[1],16)]=[tuple(map(int,x)) for x in re.findall(r'\{(\d+),(\d+),(\d+),(\d+)\}',line)]
    with args.stream.open('rb') as f,mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ) as data:
        pixels={}; records=extract(data,pixels)
    args.output.mkdir(parents=True,exist_ok=True)
    generated=set()
    for key,name in records.items():
        if key[3] not in masks: continue
        art=artwork(key,pixels[key],masks[key[3]])
        write_dds(args.output/f'{key[3]:08X}.dds',art)
        generated.add(key[3])
    assert generated==set(masks), 'Missing source texture'
    print(f'{len(generated)} nighttime emissive DDS textures generated')


if __name__=='__main__': main()
