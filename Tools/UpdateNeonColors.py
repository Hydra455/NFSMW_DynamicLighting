import argparse
import csv
import math
import mmap
import re
import struct
from pathlib import Path

from ExtractStreetLights import stadium_rim_anchors
from SupplementStreetLights import TEXTURES, placements, u32


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('stream',type=Path)
    parser.add_argument('baseline',type=Path)
    parser.add_argument('output',type=Path)
    args=parser.parse_args()
    with args.baseline.open(newline='',encoding='utf-8') as f:
        reader=csv.DictReader(f);fields=reader.fieldnames;rows=list(reader)
    neon=[r for r in rows if r['Kind']=='neon']
    solids={int(r['SolidKey'],16) for r in neon}
    marker=struct.pack('<I',0x134011);samples={}
    with args.stream.open('rb') as f,mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ) as data:
        instances={(p[2],p[3]):p for p in placements(data) if p[0] in solids}
        for match in re.finditer(marker,data):
            h=match.start()
            if h+8>len(data):continue
            t=h+8+u32(data,h+4)
            if not 80<t-h<512 or t+8>len(data) or u32(data,t)!=0x134012:continue
            size=u32(data,t+4)
            if size%8 or size>2048 or t+8+size>len(data):continue
            keys={k for k,_ in struct.iter_unpack('<II',data[t+8:t+8+size])}&{0x452ECD84,0x452F59E5,0x005FA675}
            if not keys:continue
            for name in re.findall(rb'(?:XB_|TRN_|XO_|XS_)[A-Z0-9_ ]{3,80}\x00',data[h:t]):
                solid=0xffffffff
                for ch in name[:-1]:solid=(solid*33+ch)&0xffffffff
                if solid not in solids or solid in samples or struct.pack('<I',solid) not in data[h:h+48]:continue
                end=data.find(marker,t+8)
                if not 0<end-h<20_000_000:continue
                out=[]
                for tex in sorted(keys):
                    colors={}
                    points=stadium_rim_anchors(data[h:end+4],solid,tex,TEXTURES[tex][1],stream_indices=True,color_samples=colors)
                    out.extend((p,colors[p]) for p in points if p in colors)
                if out:samples[solid]=out
    matched=0
    for r in neon:
        instance=instances.get((int(r['Section']),int(r['Instance'])))
        if not instance:continue
        solid,_,_,_,_,_,origin,matrix,_,_=instance
        p=tuple(float(r[k]) for k in ('X','Y','Z'))
        result=[]
        for local,rgb in samples.get(solid,()):
            world=tuple(origin[k]+sum(local[j]*matrix[j*3+k] for j in range(3)) for k in range(3))
            d=math.dist(p,world)
            if d<.20 and max(rgb)>30:result.append((d,rgb))
        if not result:continue
        _,rgb=min(result);r['Placement']='texture_anchor_rgb_'+''.join(f'{max(0,min(255,v)):02X}' for v in rgb);matched+=1
    with args.output.open('w',newline='',encoding='utf-8') as f:
        writer=csv.DictWriter(f,fieldnames=fields,lineterminator='\n');writer.writeheader();writer.writerows(rows)
    print(f'Matched original vertex RGB for {matched}/{len(neon)} neon anchors')


if __name__=='__main__':main()
