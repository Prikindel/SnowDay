"""Draw the tray icon at native Windows icon sizes without external fonts."""
import math
import struct
from pathlib import Path

def distance(x,y,ax,ay,bx,by):
    dx,dy = bx-ax,by-ay
    t = max(0,min(1,((x-ax)*dx+(y-ay)*dy)/(dx*dx+dy*dy)))
    return math.hypot(x-ax-t*dx, y-ay-t*dy)

def sample(x,y,size):
    edge = math.hypot(max(abs(x)-.54,0),max(abs(y)-.54,0))
    if edge > .44:
        return (0,0,0,0)
    angle = math.atan2(y,x) - math.pi/2
    angle = abs((angle+math.pi/6)%(math.pi/3)-math.pi/6)
    r = math.hypot(x,y)
    u,v = r*math.cos(angle), r*math.sin(angle)
    weight = .071 if size > 20 else .083
    if distance(u,v,0,0,.748,0)<weight or distance(u,v,.39,0,.574,.197)<weight:
        return (255,252,238,255)
    if size >= 32 and distance(u,v,.216,0,.159,.112)<.037:
        return (253,237,157,255)
    t = max(0,min(1,.52-.29*y-.20*x))
    return (round(117+121*t),round(49+137*t),round(26-16*t),255)

def frame(size):
    scale = 4 if size <= 48 else 2
    pixels = bytearray()
    for y in range(size-1,-1,-1):
        for x in range(size):
            c = [sample(2*(x+(a+.5)/scale)/size-1,2*(y+(b+.5)/scale)/size-1,size)
                 for a in range(scale) for b in range(scale)]
            active = sum(p[3]>0 for p in c)
            for i in range(3):
                pixels.append(round(sum(p[i] for p in c)/max(1,active)))
            pixels.append(round(255*active/len(c)))
    mask = bytes(((size+31)//32)*4*size)
    return struct.pack("<IiiHHIIiiII",40,size,size*2,1,32,0,len(pixels),0,0,0,0)+pixels+mask

sizes = [16,20,24,32,40,48,64,128,256]
head = struct.pack("<HHH",0,1,len(sizes))
content = b""
for n in sizes:
    bits = frame(n)
    head += struct.pack("<BBBBHHII",n%256,n%256,0,0,1,32,len(bits),6+16*len(sizes)+len(content))
    content += bits
Path("assets/snow.ico").write_bytes(head+content)
