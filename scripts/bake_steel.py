"""Bake the original steel, lacquer and dry brush masks for the Recomp draw pass."""
from pathlib import Path
from math import sin,exp,pi
import random
def soft(x):
 t=min(1,max(0,x))
 return t*t*(3-2*t)
def bell(x):
 return exp(-x*x)
def atlas():
 out=bytearray()
 rng=random.Random(296)
 # Fragments of reflected light. Positions are permanent in blade UVs.
 accents=[(rng.random(),rng.uniform(-.51,.56),rng.uniform(.012,.11),rng.uniform(.02,.065),rng.uniform(-2,2),rng.uniform(.12,.52))for i in range(24)]
 for y in range(128):
  for x in range(256):
   u=x/255.;a=2*pi*u
   grain=sin(a*4.3+y*.94)+.44*sin(a*17-y*2.36)+.18*sin(a*42+y)
   if y<96:
    sheath=y>=48
    v=2*(y%48)/47.-1
    # Outer edge along the convex side, with short accents that vary in width.
    ridge=.495+.023*sin(a*2.2)+.018*sin(a*6.5)+.009*grain
    broken=.62+.27*sin(2*a-.4)+.11*sin(6.4*a)+.08*grain
    body=bell(v/.61)*(.24+.04*grain)
    side=bell((v-ridge)/.21)*(.30+.12*broken)
    edge=bell((v-ridge)/(.050+.028*broken))*(.52+.50*broken)
    glints=sum(k*bell((u-c)/l)*bell((v-d-sl*(u-c))/r)for c,d,l,r,sl,k in accents)
    if sheath:
     # A broad wave with two interrupted brush strokes, no hard end cap.
     wave=.19*sin(1.63*a+.78)+.08*sin(3.1*a)-.07
     light=bell((v-wave)/.126)*(.34+.20*sin(2.1*a)+.062*grain)
     white=light+.23*edge+.90*glints
     chroma=body+.58*side+.11*bell((v-wave)/.33)+.10*bell((v+.46)/.09)
    else:
     white=edge+.86*glints+.20*bell((v+.35+.05*sin(a*2))/.046)*soft(sin(a*3))
     chroma=.79*body+side
    fade=soft(u*20)*soft((1-u)*25)*soft((1-abs(v))*4)
    t=soft(white*1.35+.2)
    alpha=(chroma+white*.77)*fade
    color=(255,120+127*t,62+151*t)
   else:
    # Texture coordinates are blade radius and elapsed trail lifetime.
    v=(y-96)/31
    q=u+.035*sin(v*8+4*u)+.018*sin(v*19-4*u)+.006*grain
    d=sin(q*87+v*3)+.65*sin(q*162+v*6.4)
    alpha=soft(u*5)*soft((1-u)*9)*(.38+.19*d+.48*bell((u-.78)/.19))*soft((1-v)*1.6)
    color=(255,245,226)
   out.extend(max(0,min(255,round(k)))for k in (*color,255*alpha))
 return out
if __name__=='__main__':
 data=atlas()
 assert len(data)==131072
 (Path(__file__).resolve().parents[1]/'integration/src/steel296.rgba').write_bytes(data)
