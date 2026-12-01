#!/usr/bin/env python3
"""Generate star positions for the 20x28 galaxy (24 systems). Prints C for data.c and an ASCII map."""
import random
W, H = 20, 28
NAMES = ["DENEB","VEGA","CAPELLA","ALTAIR","POLLUX","REGULUS","SPICA","PROCYON","CASTOR","SIRIUS","SOL","ANTARES",
         "MIZAR","ARCTURUS","TAU CETI","RIGEL","ALDEBARAN","BELLATRIX","FOMALHAUT","ACHERNAR","CANOPUS","ALCOR","HADAR","SHAULA"]
def dist(a,b):
    dx,dy=abs(a[0]-b[0]),abs(a[1]-b[1]); return max(dx,dy)+min(dx,dy)//2
best=None
for seed in range(1,4000):
    r=random.Random(seed); pts=[]
    for cy in range(6):
        for cx in range(4):
            x=min(W-1,cx*5+r.randint(0,3)); y=min(H-1,int(cy*4.67)+r.randint(0,2))
            pts.append((x,y))
    md=min(dist(a,b) for i,a in enumerate(pts) for b in pts[i+1:])
    if best is None or md>best[0]: best=(md,seed,pts)
md,seed,pts=best
r=random.Random(seed*7+1)
# homes: nearest to bottom-left (player), top-left, top-right, bottom-right
def near(cx,cy): return min(range(24),key=lambda i:(pts[i][0]-cx)**2+(pts[i][1]-cy)**2)
player=near(2,25); ai=[near(2,2),near(17,2),near(17,25)]
# put SOL at the player home by swapping names
names=NAMES[:]; si=names.index("SOL"); names[si],names[player]=names[player],names[si]
types=[r.randrange(6) for _ in range(24)]
maxpop=[r.choice([40,50,60,70,80,90,100,110,120]) for _ in range(24)]
print("// seed",seed,"min dist",md,"player",player,"ai",ai)
print("sys_x =",pts and [p[0] for p in pts]); print("sys_y =",[p[1] for p in pts])
print("names =",names); print("types =",types); print("maxpop =",maxpop)
g=[['.']*W for _ in range(H)]
for i,p in enumerate(pts): g[p[1]][p[0]]=chr(ord('A')+i)
print("\n".join("".join(row) for row in g))
