"""Build bounded, texture-driven spill sources and authored park ride lights."""
import collections
import csv
import math
import mmap
import re
import struct
import sys
from pathlib import Path

import ExtractWindowTextures as textures
from ExtractBuildingEmissive import category, EXTRA_SIGNS
from ExtractStreetLights import stadium_rim_anchors
from SupplementStreetLights import placements, u32

PARK = {0x4D8EE688: (0x9A1ADE94, 4.5), 0x1BDACDC9: (0xC97A82F7, 9),
        0x0E94060C: (0xC97A82F6, 7), 0x255CEF78: (0xD3054649, 5)}
PALETTE = ('36CFFF', 'FF546C', 'FFBD55', '9769FF')


def color_for(key, pixels):
    # DXT block endpoints give a cheap, deterministic hue estimate.
    w, h, fmt, _ = key
    step = 8 if fmt == 'DXT1' else 16
    colors = []
    for offset in range(step-8, len(pixels), step):
        for c in struct.unpack_from('<HH', pixels, offset):
            rgb = ((c >> 11)*255/31, ((c >> 5)&63)*255/63, (c&31)*255/31)
            if max(rgb)>95 and max(rgb)-min(rgb)>30:
                colors.append(rgb)
    if not colors:
        return 'FFE2B7'
    rgb = [sum(c[i] for c in colors)/len(colors) for i in range(3)]
    return ''.join(f'{round(55+200*v/max(rgb)):02X}' for v in rgb)


def main(stream, baseline, output, supplement=False):
    with open(baseline, newline='') as f:
        reader = csv.DictReader(f); fields = reader.fieldnames; original = list(reader)
    if not supplement:
        original = [r for r in original if r['Kind'] not in ('emissive_spill','park_decor','window_spill')]
    masks={}
    for line in (Path(__file__).resolve().parent.parent/'WindowMasks.h').read_text().splitlines():
        match=re.search(r'0x([0-9A-Fa-f]+)u',line)
        if match:
            masks[int(match[1],16)]=[((int(a)+int(c))/288,(int(b)+int(d))/256) for a,b,c,d in re.findall(r'\{(\d+),(\d+),(\d+),(\d+)\}',line)]
    known = {}; pixels = {}; window_candidate=textures.candidate
    textures.candidate = lambda name: (name in EXTRA_SIGNS or category(name)=='ConcessionSign') if supplement else (category(name) is not None or window_candidate(name))
    with open(stream,'rb') as f, mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ) as data:
        names = textures.extract(data,pixels,known)
        kinds = {k: category(names[v]) or 'Window' for k,v in known.items() if category(names[v]) or v[3] in masks}
        hues = {k: ('FFDCA8' if kinds[k]=='Window' else color_for(v,pixels[v])) for k,v in known.items() if k in kinds}
        instances = list(placements(data)); wanted = {p[0] for p in instances}
        marker = struct.pack('<I',0x134011); found = {}
        for match in re.finditer(marker,data):
            h = match.start(); t = h+8+u32(data,h+4)
            if not 80<t-h<512 or t+8>len(data) or u32(data,t)!=0x134012: continue
            size = u32(data,t+4)
            if size%8 or size>2048 or t+8+size>len(data): continue
            keys = {k for k,_ in struct.iter_unpack('<II',data[t+8:t+8+size])}
            for name in re.findall(rb'(?:XB_|TRN_|XO_|XS_)[A-Z0-9_ ]{3,80}\x00',data[h:t]):
                solid=0xffffffff
                for ch in name[:-1]: solid=(solid*33+ch)&0xffffffff
                if solid not in wanted or solid in found or struct.pack('<I',solid) not in data[h:h+48]: continue
                relevant=keys & kinds.keys()
                if solid in PARK: relevant |= keys & {PARK[solid][0]}
                if not relevant: continue
                end=data.find(marker,t+8)
                if not 0<end-h<20_000_000: continue
                mesh=data[h:end+4]; candidates=[]
                for tex in sorted(relevant):
                    park=solid in PARK and tex==PARK[solid][0]
                    mode=kinds.get(tex)
                    if not park and mode in ('WheelTrim','CoasterTrim'): continue
                    concession=mode=='ConcessionSign'
                    centers=([(u,v) for u in (.2,.43,.7,.85) for v in (.12,.35,.65,.87)] if supplement else [(.25,.25),(.5,.5),(.75,.75)]) if park else [(.16,.12),(.5,.12),(.84,.12)] if concession else masks[known[tex][3]] if mode=='Window' else [(.25,.5),(.5,.5),(.75,.5)]
                    if supplement and solid==0x1BDACDC9:centers=[(.18,.12),(.68,.87),(.5,.12)]
                    colors={}
                    points=stadium_rim_anchors(mesh,solid,tex,centers,stream_indices=True,color_samples=colors if mode=='VertexNeon' else None)
                    chosen=[]; spacing=(2.8 if supplement else PARK[solid][1]) if park else 4 if concession else 20 if mode=='Window' else 12
                    for p in points:
                        if any(math.dist(p,q)<spacing for q in chosen): continue
                        rgb=colors.get(p)
                        if mode=='VertexNeon' and (not rgb or max(rgb)<45): continue
                        hue=PALETTE[len(chosen)%len(PALETTE)] if park else ''.join(f'{v:02X}' for v in rgb) if rgb else hues[tex]
                        chosen.append(p); candidates.append(('park_decor' if park or concession else 'window_spill' if mode=='Window' else 'emissive_spill',p,hue))
                        if len(chosen)>=(220 if supplement and park else 70 if park else 8): break
                if candidates: found[solid]=candidates
    added=[]; grid=collections.defaultdict(list)
    if supplement:
        for r in original:
            kind=r['Kind']
            if kind not in ('park_decor','emissive_spill'):continue
            p=tuple(float(r[a]) for a in 'XYZ')
            spacing=2.8 if kind=='park_decor' else 9
            grid[(kind,*(math.floor(v/spacing) for v in p))].append(p)
    for key,name,section,ordinal,lo,hi,origin,matrix,flags,override in instances:
        candidates=[]
        for kind,local,hue in found.get(key,()):
            p=tuple(origin[k]+sum(local[j]*matrix[j*3+k] for j in range(3)) for k in range(3))
            if not all(lo[k]-.35<=p[k]<=hi[k]+.35 for k in range(3)): continue
            if kind=='window_spill' and not lo[2]+1.5<=p[2]<=lo[2]+15: continue
            candidates.append((kind,p,hue))
        windows=0
        for kind,p,hue in sorted(candidates,key=lambda item:(item[0]=='window_spill',item[1][2])):
            if kind=='window_spill':
                if windows>=2: continue
                windows+=1
            spacing=(2.8 if supplement else 4) if kind=='park_decor' else 14 if kind=='window_spill' else 9
            cell=tuple(math.floor(v/spacing) for v in p)
            x,y,z=cell
            if any(math.dist(p,q)<spacing for i in range(x-1,x+2) for j in range(y-1,y+2) for k in range(z-1,z+2) for q in grid.get((kind,i,j,k),())): continue
            grid[(kind,*cell)].append(p)
            row=[name,section,*[f'{v:.4f}' for v in (*p,*origin,*lo,*hi)],ordinal,f'{key:08X}',f'{flags:08X}',override,'texture_anchor_rgb_'+hue,kind]
            added.append(dict(zip(fields,row)))
    assert added and any(r['Kind']=='park_decor' for r in added)
    with open(output,'w',newline='') as f:
        writer=csv.DictWriter(f,fieldnames=fields,lineterminator='\n');writer.writeheader();writer.writerows(original+added)
    print('Added:',collections.Counter(r['Kind'] for r in added),'sections:',len({r['Section'] for r in added}))
    print('Park:',collections.Counter(r['Model'] for r in added if r['Kind']=='park_decor'))


if __name__=='__main__': main(*sys.argv[1:])
