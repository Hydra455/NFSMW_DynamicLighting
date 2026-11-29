"""Generate original procedural lunar artwork as a 256x256 BGRA DDS."""
import math
import random
import struct
from pathlib import Path

side = 256
rng = random.Random(641)
basins = [
    (-.31, -.22, .31, .21), (.25, -.29, .28, .18),
    (.38, .18, .22, .19), (-.44, .29, .19, .16),
    (.04, -.03, .17, .14), (.16, .44, .14, .12),
]
craters = [(rng.uniform(-.86,.86),rng.uniform(-.86,.86),rng.uniform(.025,.10),rng.uniform(.035,.12)) for _ in range(78)]
noise_grids = {n: [[rng.random() for _ in range(n+1)] for _ in range(n+1)] for n in (5,11,25,57)}
def noise(u,v,n):
    a=(u+1)*.5*n; b=(v+1)*.5*n
    x=int(a);y=int(b);s=a-x;t=b-y
    s=s*s*(3-2*s);t=t*t*(3-2*t)
    g=noise_grids[n]
    return (g[y][x]*(1-s)+g[y][x+1]*s)*(1-t)+(g[y+1][x]*(1-s)+g[y+1][x+1]*s)*t-.5
pixels = bytearray()
def clamp(a): return max(0., min(1., a))
for y in range(side):
    for x in range(side):
        u = (x+.5)*2/side-1
        v = (y+.5)*2/side-1
        r = math.hypot(u,v)
        if r>=1:
            pixels.extend((0,0,0,0)); continue
        z=math.sqrt(max(0,1-r*r))
        value=.76 + sum(amplitude*noise(u,v,n) for n,amplitude in ((5,.24),(11,.16),(25,.09),(57,.04)))
        for cx,cy,radius,depth in basins:
            value-=depth*math.exp(-((u-cx)**2+(v-cy)**2)/(radius*radius))
        for cx,cy,radius,depth in craters:
            q=math.hypot(u-cx,v-cy)/radius
            if q<1.35:
                value+=depth*(.9*math.exp(-((q-.92)/.15)**2)-.7*math.exp(-(q/.65)**2))
        value+=rng.uniform(-.018,.018)
        value=clamp(value*(.85+.15*z))
        alpha=clamp((1-r)*side*.5)
        b=int(value*255)
        pixels.extend((b,b,b,int(alpha*255)))
header=bytearray(128)
def write(offset, value): struct.pack_into('<I',header,offset,value)
for offset,value in [(0,0x20534444),(4,124),(8,0x100f),(12,side),(16,side),(20,side*4),(76,32),(80,0x41),(88,32),(92,0xff0000),(96,0xff00),(100,0xff),(104,0xff000000),(108,0x1000)]:
    write(offset,value)
(Path(__file__).resolve().parents[1]/'Shaders'/'Moon.dds').write_bytes(header+pixels)
