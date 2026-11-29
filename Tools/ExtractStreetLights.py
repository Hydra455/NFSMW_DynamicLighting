import argparse
import csv
import math
import mmap
import re
import struct
from pathlib import Path


LAMP_NAME = re.compile(r"^XO_.*(?:street.?light|light.?pole|light.?post|park.?lamp|iron.?lamp)", re.I)
SIGNAL_NAME = re.compile(r'^XO_TrafficLight', re.I)
FIXTURE_NAME = re.compile(r'^XO_(?:Tollbooth_Light|MegaLight|Tunnel_?Light|CageLight|CourtLight|IF_PowerLight|CanopyLight|LightFixture|CarwashLight|ExtLight|Floodlight|Spotlight|Bowllight)', re.I)

# Model-space emitter centers estimated from the highest-detail stock mesh vertices.
# Hashes are the scenery info's LOD0 solid keys, not truncated scenery names.
ANCHORS = {
    0x58496BA8: [(0,-2.83,8.38)],
    0xAEE36556: [(0,-2.83,8.38)],
    0x048DA638: [(0,-2.83,8.38)],
    0x049FBEB9: [(0,-2.83,8.38)],
    0x13288C4A: [(0,-6.29,9.90)],
    0x6022C90B: [(0,-12.65,9.90)],
    0xA543A869: [(0,-6.03,12.90)],
    0x2FC6951B: [(0,-6.03,12.90)],
    0x9A139054: [(0,-4.25,9.35)],
    0xE70DCD15: [(-.003,-3.873,10.247),(-.003,3.880,10.247)],
    0xA6FE9745: [(-.003,-3.873,8.671),(-.003,3.880,8.671)],
    0x2626D82E: [(0,-2.83,8.32),(0,2.83,8.32)],
    0x92D18C7F: [(0,-.72,8.65),(.72,0,8.65)],
    0xDFCBC940: [(0,1.13,12.22)],
    0x8C325EAC: [(-.82,0,6.90),(.82,0,6.90),(0,-.82,6.90),(0,.82,6.90)],
    0x732114EF: [(0,0,4.50)],
    0xFD85FF1E: [(0,-3.50,9.48)],
    0x274D6950: [(0,0,5.05)],
    0xC2AC3EF2: [(0,0,5.05)],
    0xAC9F8E94: [(0,-3.30,7.71)],
    0xBE0AA00F: [(0,0,4.85)],
    0x12554271: [(0,0,7.1)],
    0xC49C3D4C: [(0,0,7.1)],
    0xE55BB809: [(0,-3.9,.50)],
    0x07D9FC0E: [(0,-2.83,8.38)],
    0x54D438CF: [(0,-2.83,8.38)],
    0xA1CE7590: [(.12,0,-1.20)],
    0xEEC8B251: [(.10,0,-.89)],
    0x01817803: [(.22,.20,.20)],
    0x61BD6F12: [(.05,.03,-.19)],
    0xEB90BF9C: [(0,-.40,.025)],
    0x22063620: [(0,0,-.30)],
    0x6F0072E1: [(0,0,-.43)],
    0xBBFAAFA2: [(0,0,-.19)],
    0x3F5A6579: [(0,0,-.20)],
    0x9DE4525C: [(-.24,0,4.35)],
    0x229D8580: [(0,-1.43,10.85),(0,1.22,10.85)],
    0x1440CC3B: [(0,0,.30)],
    0x97439DB8: [(0,-.36,.20)],
    0x9EC10529: [(0,0,18.15)],
    0x38B57EAB: [(0,0,40.95)],
    0x485E2605: [(0,0,28.6)],
    0xEF1799A0: [(0,-6.2,32.5),(0,6.2,32.5)],
    0xF8249B1A: [(0,-.38,11.8)],
    0x1978DAC3: [(-.02,.70,-1.72)],
    0x27042FE4: [(-.01,-.025,.80)],
    0x7151B34F: [(-1.935,-2.865,-.32)],
    0x2993B17C: [(-1.761,-.559,.508),(-.059,-.559,.508),(1.948,-.559,.508)],
    0xEDCAFC38: [(-1.761,-.03,.018),(-.059,-.03,.018),(1.948,-.03,.018)],
    0xB6735441: [(0,0,.02)],
    0x75020819: [(3436.150,1079.652,75.226),(3436.185,1078.795,75.226),(3436.225,1077.785,75.226),(3390.826,1079.443,75.172),(3390.863,1080.300,75.172),(3390.906,1081.311,75.172)],
}

ANCHORS[0xEF1799A0]=[(.85,y,z) for z,ys in ((32.3,(-6.38,-3.88,-.20,3.78,6.38)),(29.24,(-3.88,-.20,3.78)),(26.0,(-6.38,-3.88,0,3.78,6.38))) for y in ys]
ANCHORS[0x38B57EAB]=[(x,y,40.44) for x,y in ((1.844,-1.809),(-1.661,-1.722),(-1.978,1.804),(2.230,-.028),(-2.464,-.028),(-.029,-2.408),(-.025,2.621),(1.781,1.859))]
ANCHORS[0x485E2605]=[(x,y,28.16) for x,y in ((-.018,1.826),(-.020,-1.678),(1.285,-1.261),(-1.378,1.257),(-1.157,-1.199),(1.241,1.295),(1.554,-.019),(-1.716,-.019))]
ANCHORS[0x9EC10529]=[(x,y,17.94) for x,y in ((-.020,-1.065),(-.019,1.171),(-.745,-.759),(.784,.832),(.984,-.007),(-1.102,-.007),(-.886,.807),(.812,-.798))]

PROFILES={
    0x01817803:'tunnel_running',0x61BD6F12:'tunnel_long',0xEB90BF9C:'tunnel_round',
    0x22063620:'tunnel_round',0x6F0072E1:'tunnel_round',0xBBFAAFA2:'tunnel_round',
    0x9EC10529:'flood',0x38B57EAB:'flood',0x485E2605:'flood',
    0xEF1799A0:'flood',0xF8249B1A:'flood',0x229D8580:'flood',0x9DE4525C:'flood',
    0x1978DAC3:'gas',
    0x27042FE4:'amber_beacon',
    0x2993B17C:'tunnel_long',0xEDCAFC38:'tunnel_long',
    0xB6735441:'amber_beacon',
    0x75020819:'tunnel_long',
}
for _key in (0xEF1799A0,0x38B57EAB,0x485E2605,0x9EC10529): PROFILES[_key]='flood_bulb'

MERGED_FIXTURES={
    0xEAB52F2C:(36,'ceiling_bulb',8),
    0xC9A74E1D:(36,'ceiling_bulb',62),
    0xC9A78E28:(36,'ceiling_bulb',62),
    0xA1432272:(36,'ceiling_bulb',62),
    0x0644F1E3:(36,'street',31),
    0xCEE3651B:(36,'street',31),
    0xCEE375DE:(36,'street',31),
    0xF0FB9991:(36,'tunnel_round',16),
    0xF2FD946D:(36,'tunnel_round',16),
    0x04E7724A:(36,'tunnel_round',36),
    0x38A3CE04:(60,'tunnel_long',12),
    0x4D1DC93A:(60,'tunnel_long',12),
    0x63A58C63:(60,'tunnel_running',12),
    0x63A5C7F5:(60,'tunnel_running',12),
    0xB7188E04:(36,'fixture',20),
    0xB718966B:(36,'fixture',20),
    0x3282D241:(36,'fixture',19),
    0x32835EA2:(36,'fixture',19),
    0x82DD19F1:(36,'fixture',19),
    0x1C94612E:(36,'tunnel_long',14),
    0x4E7118AD:(36,'tunnel_long',14),
    0x4E71A50E:(36,'tunnel_long',14),
}

def merged_anchors(stream):
    results={}
    for key,(stride,kind,expected) in MERGED_FIXTURES.items():
        cursor=0
        while (offset:=stream.find(struct.pack('<I',key),cursor))>=0:
            cursor=offset+4
            header=stream.rfind(struct.pack('<I',0x134011),max(0,offset-48),offset)
            if header<0 or offset+44>len(stream):
                continue
            lo=struct.unpack_from('<3f',stream,offset+16)
            hi=struct.unpack_from('<3f',stream,offset+32)
            end=stream.find(struct.pack('<I',0x134011),offset+4)
            if end<0:
                continue
            vertex=stream.find(struct.pack('<I',0x134B01),offset,end)
            if vertex<0:
                continue
            finish=vertex+8+struct.unpack_from('<I',stream,vertex+4)[0]
            start=vertex+8
            while start<finish and stream[start]==0x11:
                start+=1
            if finish>end or start>=finish or (finish-start)%stride:
                continue
            points=set(struct.unpack_from('<3f',stream,i) for i in range(start,finish,stride))
            if not points or not all(all(lo[k]-.1<=p[k]<=hi[k]+.1 for k in range(3)) for p in points):
                continue
            groups=[]
            while points:
                group=[min(points)]
                points.remove(group[0])
                for p in group:
                    nearby={q for q in points if math.dist(p,q)<(.8 if key==0xF0FB9991 else 1.8)}
                    points-=nearby
                    group.extend(sorted(nearby))
                if len(group)!=expected:
                    if key in (0x0644F1E3,0xCEE3651B,0xCEE375DE) and len(group)==5:
                        continue
                    if key in (0x3282D241,0x32835EA2,0x82DD19F1) and len(group)==8:
                        continue
                    if key==0xF0FB9991 and len(group)==1:
                        continue
                    groups=[]
                    break
                lower=tuple(min(p[k] for p in group) for k in range(3))
                upper=tuple(max(p[k] for p in group) for k in range(3))
                if math.dist(lower,upper)>5.0:
                    groups=[]
                    break
                z=upper[2]-.65 if key in (0x0644F1E3,0xCEE3651B,0xCEE375DE) else lower[2]-.10
                groups.append(((lower[0]+upper[0])*.5,(lower[1]+upper[1])*.5,z))
            if groups:
                results[key]=(kind,sorted(groups))
                break
    return results


def stadium_rim_anchors(stream, solid, texture=0xB3FCEA69, centers=None, stream_indices=False, color_samples=None):
    if centers is None:centers=[(pixel/256,10.5/64) for pixel in (8,32,54,76,96,115,136,156,177,197,220,244)]
    cursor=0
    while (offset:=stream.find(struct.pack('<I',solid),cursor))>=0:
        cursor=offset+4
        header=stream.rfind(struct.pack('<I',0x134011),max(0,offset-48),offset)
        if header<0: continue
        end=stream.find(struct.pack('<I',0x134011),offset+4)
        tex=header+8+struct.unpack_from('<I',stream,header+4)[0]
        if struct.unpack_from('<I',stream,tex)[0]!=0x134012: continue
        size=struct.unpack_from('<I',stream,tex+4)[0]
        if size%8 or size>8192: continue
        keys=[k for k,_ in struct.iter_unpack('<II',stream[tex+8:tex+8+size])]
        if texture not in keys: continue
        material=stream.find(struct.pack('<I',0x134B02),offset,end)
        vertex=stream.find(struct.pack('<I',0x134B01),offset,end)
        indices=stream.find(struct.pack('<I',0x134B03),offset,end)
        if min(material,vertex,indices)<0: continue
        def span(p):
            finish=p+8+struct.unpack_from('<I',stream,p+4)[0]; start=p+8
            while start<finish and stream[start]==0x11:start+=1
            if stream_indices and struct.unpack_from('<I',stream,p)[0]==0x134B01 and (finish-start)%4 and start-(p+8)>=4-(finish-start)%4:
                start-=4-(finish-start)%4
            return start,finish
        ms,me=span(material);vs,ve=span(vertex);ix,ie=span(indices)
        if (me-ms)%104:continue
        mats=[struct.unpack_from('<26I',stream,p) for p in range(ms,me,104)]
        streams=[];p=vertex
        while p+8<=end and struct.unpack_from('<I',stream,p)[0]==0x134B01:
            s,e=span(p);streams.append((s,e));p=e
        def partition(stream_no,material_no):
            if stream_no==len(streams):return [] if material_no==len(mats) else None
            s,e=streams[stream_no];total=0
            for j in range(material_no,len(mats)):
                total+=mats[j][15]
                if not total:continue
                for stride in (36,60):
                    if total*stride!=e-s:continue
                    rest=partition(stream_no+1,j+1)
                    if rest is not None:
                        layout=[];first=s
                        for m in mats[material_no:j+1]:layout.append((first,stride));first+=m[15]*stride
                        return layout+rest
            return None
        layout=partition(0,0)
        if layout is None:continue
        result=[]
        for m,(first,stride) in zip(mats,layout):
            count=m[15]
            if (m[6]&255)!=keys.index(texture):continue
            verts=[struct.unpack_from('<9f',stream,first+i*stride) for i in range(count)]
            colors=[struct.unpack_from('<I',stream,first+i*stride+24)[0] for i in range(count)] if color_samples is not None else None
            if not all(all(math.isfinite(q) for q in p[:3]) for p in verts):continue
            index_start=ix+2*m[17]; index_end=index_start+2*m[23]
            if index_end>ie or m[23]%3:break
            triangles=list(struct.iter_unpack('<3H',stream[index_start:index_end]))
            if stream_indices and triangles:
                stream_start=next(s for s,e in streams if s<=first<e)
                base=(first-stream_start)//stride
                low=min(min(t) for t in triangles);high=max(max(t) for t in triangles)
                if base<=low and high<base+count:
                    triangles=[tuple(i-base for i in t) for t in triangles]
                elif high>=count:
                    continue
            for tri in triangles:
                if max(tri)>=count:continue
                a,b,c=[verts[i] for i in tri]
                u0,v0=a[7:9];u1,v1=b[7:9];u2,v2=c[7:9];den=(v1-v2)*(u0-u2)+(u2-u1)*(v0-v2)
                if abs(den)<1e-7:continue
                if not all(math.isfinite(q) and abs(q)<100 for q in (u0,u1,u2,v0,v1,v2)):continue
                for tile in range(math.floor(min(u0,u1,u2)),math.ceil(max(u0,u1,u2))):
                    for row, (cu,cv) in ((row,center) for row in range(math.floor(min(v0,v1,v2)),math.ceil(max(v0,v1,v2))) for center in centers):
                        u=tile+cu;v=row+cv
                        x=((v1-v2)*(u-u2)+(u2-u1)*(v-v2))/den;y=((v2-v0)*(u-u2)+(u0-u2)*(v-v2))/den;z=1-x-y
                        if min(x,y,z)<-1e-5:continue
                        p=tuple(a[k]*x+b[k]*y+c[k]*z for k in range(3))
                        normal=tuple(a[k]*x+b[k]*y+c[k]*z for k in range(3,6))
                        p=tuple(p[k]+.08*normal[k] for k in range(3))
                        if not any(math.dist(p,q)<.15 for q in result):
                            result.append(p)
                            if colors is not None:
                                rgb=tuple(round(sum(((colors[i]>>shift)&255)*w for i,w in zip(tri,(x,y,z)))) for shift in (16,8,0))
                                color_samples[p]=rgb
                        if len(result)>2000:return []
        if result:return sorted(result)
    return []


def extract(stream):
    merged=merged_anchors(stream)
    lens=stadium_rim_anchors(stream,0xEF1799A0,0xFC9A4F11,[(.5,.25)])
    if len(lens)==13:ANCHORS[0xEF1799A0]=lens
    for solid in (0xC38BCC16,0x222DCC4C):
        points=stadium_rim_anchors(stream,solid)
        if points:ANCHORS[solid]=points;PROFILES[solid]='flood_bulb'
    for solid in (0x4E7118AD,0x4E71A50E,0x1C94612E):
        points=stadium_rim_anchors(stream,solid,0x2FA656E3,[(.5,.5)])
        if points:
            merged[solid]=('ceiling_bulb',[(x,y,z-.38) for x,y,z in points])
    points=stadium_rim_anchors(stream,0x5DCF8114,0x96FC75C3,[(.5,.65)])
    if points:ANCHORS[0x5DCF8114]=points;PROFILES[0x5DCF8114]='ceiling_bulb'
    ceiling_textures={
        0xC567BAC7:[(x/256,y/256) for x in (20,57,95,132,170,207,245) for y in (38,125,215)],
        0x725F13D9:[(x/256,y/256) for x in (32,97,159,225) for y in (32,97,159,225)],
        0x1FCE36C8:[(x/256,y/256) for x in (64,192) for y in (64,192)],
        0xFEABCF59:[(.5,.52)],
        0x4A7C79D2:[(x/256,.5) for x in (29,79,129,178,227)],
        0xA3BCC416:[(.5,.55)],
        0x4627AED2:[(.79,.25)],
        0x2FA656E3:[(.5,.5)],
    }
    for texture,centers in ceiling_textures.items():
        cursor=0;solids=set()
        while (offset:=stream.find(struct.pack('<I',texture),cursor))>=0:
            cursor=offset+4
            tex=stream.rfind(struct.pack('<I',0x134012),max(0,offset-2048),offset)
            if tex<0 or offset>=tex+8+struct.unpack_from('<I',stream,tex+4)[0] or (offset-tex-8)%8:continue
            header=stream.rfind(struct.pack('<I',0x134011),max(0,tex-512),tex)
            if header<0 or header+8+struct.unpack_from('<I',stream,header+4)[0]!=tex:continue
            for name in re.findall(rb'(?:XB_|TRN_|XO_|XS_)[A-Z0-9_ ]{3,80}\x00',stream[header:tex]):
                solid=0xffffffff
                for byte in name[:-1]:solid=(solid*33+byte)&0xffffffff
                if struct.pack('<I',solid) in stream[header:header+48]:solids.add(solid)
        for solid in solids:
            if solid in ANCHORS or solid in merged or solid in (0x19796724,0x1979F385):continue
            points=stadium_rim_anchors(stream,solid,texture,centers)
            if points:ANCHORS[solid]=points;PROFILES[solid]='ceiling_bulb'
    marker = struct.pack('<I', 0x80034100)
    cursor = 0
    sections = 0
    rejected = 0
    rows = []
    while (offset := stream.find(marker, cursor)) >= 0:
        cursor = offset + 4
        if offset + 8 > len(stream):
            break
        size = struct.unpack_from('<I', stream, offset + 4)[0]
        end = offset + 8 + size
        if end > len(stream):
            continue
        p = offset + 8
        chunks = {}
        while p + 8 <= end:
            kind, length = struct.unpack_from('<II', stream, p)
            p += 8
            if p + length > end:
                break
            chunks[kind] = (p, length)
            p += length
        if p != end or not all(k in chunks for k in (0x34101, 0x34102, 0x34103)):
            continue
        header, hs = chunks[0x34101]
        infos, ins = chunks[0x34102]
        instances, ils = chunks[0x34103]
        padding = (-instances) % 16
        if hs < 16 or ins % 72 or ils < padding or (ils-padding) % 64:
            rejected += 1
            continue
        section = struct.unpack_from('<I', stream, header + 12)[0]
        overrides={}
        if 0x34106 in chunks:
            hook_start,hook_size=chunks[0x34106]
            if hook_size%4==0:
                overrides={instance:override for override,instance in struct.iter_unpack('<HH',stream[hook_start:hook_start+hook_size])}
        names = [stream[i:i+24].split(b'\0')[0].decode('ascii','replace') for i in range(infos,infos+ins,72)]
        sections += 1
        for at in range(instances+padding, instances+ils, 64):
            index = struct.unpack_from('<h', stream, at+62)[0]
            if not 0 <= index < len(names):
                rejected += 1
                continue
            name=names[index]
            solid=struct.unpack_from('<I',stream,infos+index*72+24)[0]
            ordinal=(at-instances-padding)//64
            flags=struct.unpack_from('<I',stream,at+24)[0]
            kind='signal' if SIGNAL_NAME.search(name) else 'street' if LAMP_NAME.search(name) else 'fixture' if FIXTURE_NAME.search(name) else None
            if solid==0x1978DAC3:
                kind='gas'
            if solid in (0x2993B17C,0xEDCAFC38):
                kind='fixture'
            if solid==0xB6735441:
                kind='amber_beacon'
            if solid in merged and kind is None:
                kind=merged[solid][0]
            if solid in ANCHORS and solid in PROFILES and kind is None:
                kind=PROFILES[solid]
            if not kind:
                continue
            if 'trafficlightcable' in name.lower() or ('tollbooth' in name.lower() and solid!=0x27042FE4):
                continue
            if solid in (0x07D9FC0E,0x54D438CF):
                kind='street'
            elif kind=='signal':
                continue
            if solid not in ANCHORS and solid not in merged:
                continue
            kind=PROFILES.get(solid,kind)
            lo=struct.unpack_from('<3f', stream,at)
            hi=struct.unpack_from('<3f', stream,at+12)
            base=struct.unpack_from('<3f', stream,at+32)
            if not all(math.isfinite(x) for x in (*lo,*hi,*base)) or any(a>b for a,b in zip(lo,hi)):
                rejected += 1
                continue
            if solid in merged and max(abs(x) for x in base)<.01:
                profile,heads=merged[solid]
                for head in heads:
                    if all(lo[k]-1<=head[k]<=hi[k]+1 for k in range(3)):
                        rows.append((name,section,*head,*base,*lo,*hi,ordinal,solid,flags,overrides.get(ordinal,-1),'mesh_cluster',profile))
                continue
            if solid in ANCHORS:
                rotation=tuple(v/8192 for v in struct.unpack_from('<9h',stream,at+44))
                transformed=[tuple(base[k]+sum(local[j]*rotation[j*3+k] for j in range(3)) for k in range(3)) for local in ANCHORS[solid]]
                validated_hi=hi
                if solid==0xE70DCD15 and all(abs(rotation[j])<.03 for j in (2,5,6,7)) and .5<rotation[8]<2:
                    short_bound=base[2]+9.0653896*rotation[8]
                    if abs(hi[2]-short_bound)<.15:
                        validated_hi=(hi[0],hi[1],base[2]+10.640708*rotation[8])
                if all(all(lo[k]-1<=head[k]<=validated_hi[k]+1 for k in range(3)) for head in transformed):
                    for head in transformed:
                        rows.append((name,section,*head,*base,*lo,*hi,ordinal,solid,flags,overrides.get(ordinal,-1),'model_anchor',kind))
                    continue
    return rows, sections, rejected


def main():
    parser=argparse.ArgumentParser(description='Extract MW 2005 scenery lamp positions from a raw STREAML2RA.BUN.')
    parser.add_argument('stream',type=Path)
    parser.add_argument('output',type=Path)
    args=parser.parse_args()
    with args.stream.open('rb') as file, mmap.mmap(file.fileno(),0,access=mmap.ACCESS_READ) as data:
        rows,sections,rejected=extract(data)
    if not sections or not rows:
        raise SystemExit('No valid lamp scenery records found; check that this is the uncompressed MW 2005 stream.')
    seen=set()
    unique=[]
    for row in rows:
        key=(row[-1],*tuple(round(x*4) for x in row[2:5]))
        if key not in seen:
            seen.add(key)
            unique.append(row)
    with args.output.open('w',newline='',encoding='utf-8') as f:
        writer=csv.writer(f,lineterminator='\n')
        writer.writerow(['Model','Section','X','Y','Z','OriginX','OriginY','OriginZ','MinX','MinY','MinZ','MaxX','MaxY','MaxZ','Instance','SolidKey','Flags','OverrideIndex','Placement','Kind'])
        for row in unique:
            writer.writerow([row[0],row[1],*[f'{v:.4f}' for v in row[2:14]],row[14],f'{row[15]:08X}',f'{row[16]:08X}',row[17],row[-2],row[-1]])
    print(f'Sections: {sections}; rejected: {rejected}; lamp candidates: {len(rows)}; unique estimates: {len(unique)}')


if __name__=='__main__':
    main()
