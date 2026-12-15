"""Generate two scar profiles, relief and four procedural red plumes."""
from pathlib import Path
from math import sin,exp,cos,pi
def ease(t):
 x=min(1,max(0,t))
 return x*x*(3-2*x)
def gaussian(t):return exp(-t*t)
def sample(x,y,k):
 # Core outline in the previous atlas coordinates, with margin for bruising.
 u=1.19*(x-63.5)/63.5;v=1.34*(y-31.5)/31.5
 z=u+.035*sin(12*v+7*k)+.016*sin(35*v+5*k)
 line=.103*sin(6*z+2*k)+.068*sin(14*z-2*k)+.032*sin(27*z+.4)
 if k:line+=.17*z
 d=v-line
 grain=.48*sin(45*u+13*v)+.31*sin(27*v-18*u)+.21*sin(99*u-52*v)
 shape=ease((.87-abs(z))/.62)
 width=(.13+.04*sin(17*z+5*k)+.039*grain+.015*sin(32*v))*shape
 # Flaked-out divots interrupt the two lips at different positions.
 a=abs(d)-width
 for j,(cx,cy,rx,ry) in enumerate(((-.51,.105,.088,.137),(-.29,-.119,.106,.105),
       (-.08,.135,.127,.074),(.19,-.102,.067,.128),(.38,.12,.126,.086),(.58,-.066,.062,.063))):
  ax=(z-cx-.047*sin(3*j+k*5)-.02*grain)/rx
  ay=(d-(1-2*k)*cy+.027*sin(37*z+j))/ry
  a=min(a,((ax*ax+ay*ay)**.5-1)*min(rx,ry))
 # Secondary splits end in tapered points.
 for start,direction,height,extent in [(-.48,-1,.46,.42),(.06,1,.53,.31),(.3,-1,.30,.43),(-.24,1,.33,.29)]:
  t=(z-start)/extent
  if 0<t<1:
   h=direction*(1-2*k)*height*(t+.12*sin(6*t))
   a=min(a,abs(d-h)*.68-(.068+.014*grain)*(1-t))
 cover=ease((1.15-abs(u))/.30)*ease((1.28-abs(v))/.36)
 taper=ease((.93-abs(z))/.16)
 # Radial falloff with broken edges, short parallel scuffs and exposed chips.
 nick=sin(12*u+21*v+3*k+.76*sin(8*u+2*v))
 patch=ease(.55+.42*sin(14*z-6*v+2*k)+.42*grain)
 wear=gaussian((a-.22)/.32)*(.28+.72*patch)*ease((a+.02)/.23)*ease((1.06-abs(z))/.4)
 scratch=wear*(ease((nick-.55)*2.4)+.15*grain)
 basin=gaussian(a/.41)*(.65+.35*shape)
 fold=gaussian((a-.119-.023*grain)/.078)*(.78+.19*grain)
 strata=.5+.29*sin(19*z+8*d+2*k)+.21*sin(29*d-14*z)
 shelf=gaussian((a-.17-.045*grain)/.106)*(.25+.75*strata)
 fold=fold*(.35+.62*strata)+.63*shelf
 depth=(-.102*basin-.244*ease((.084-a)/.208)+.104*fold)*taper+.024*scratch
 return a,grain,cover,taper,wear,scratch,basin,fold,depth,z,v
def tile(data,focus):
 a,grain,cover,taper,wear,scratch,basin,fold,_,z,v=data
 core=ease((.014-a)/.071)*taper
 heat=ease((-a-.013)/.132)*(.77+.18*sin(13*z+4*v)+.06*grain)*taper
 color=[0.,0.,0.];alpha=0.
 def blend(rgb,v):
  nonlocal alpha
  f=min(1,max(0,v))
  for i in range(3):color[i]=color[i]*(1-f)+f*rgb[i]
  alpha+=f*(1-alpha)
 blend((74,31,29),.34*basin+.22*wear)
 blend((154,111,86),.22*wear+.27*scratch)
 blend((33,16,21),.38*gaussian((a-.25)/.115)*taper*(.54+.35*grain))
 blend((133,59,43),.48*fold*taper)
 if focus:
  fleck=ease(.55+.49*grain+.28*sin(47*z-7*v))
  blend((237,188,144),(.23+.49*fleck)*gaussian((a-.105)/.133)*taper)
  blend((255,109,74),.35*gaussian(a/.35)*taper)
 blend((35,7,16) if not focus else (85,21,19),.99*gaussian((a-.012)/.093)*taper)
 blend((132,12,20) if not focus else (87,26,23),.97*core)
 blend((252,54,31) if not focus else (255,163,120),heat*.78 if not focus else heat*.42)
 # A dark occluded trough separates exposed chips from the skin.
 blend((33,9,15),.47*ease((.078-a)/.14)*taper)
 lip=gaussian((a-.143-.042*grain)/.126)*taper
 flecks=ease(.4+.66*grain+.39*sin(32*z+22*v)+.17*sin(68*v+99*z))
 blend((242,207,148),lip*(.21+.71*flecks)+.24*max(scratch,0))
 blend((72,41,28),.41*gaussian((a-.31)/.105)*taper*flecks)
 if focus:
  # Broken, pale ridges visible through the glow in the training footage.
  rim=gaussian((a-.12-.046*grain)/.092)*taper
  scuffed=gaussian((a-.22)/.19)*taper*fleck
  # A fractured rim, with skin showing through between chips.
  grain2=sin(14*z+11*v+sin(21*v))*.5+.5
  blend((255,219,178),(.24+.70*fleck)*rim*(.62+.58*grain2)+.26*scuffed)
  cover*=.61+.30*ease((.14-a)/.18)+.09*fleck
 return [max(0,min(255,round(x/max(alpha,.0001))))for x in color]+[round(255*alpha*cover)]
def atlas():
 # Directional responses of a shallow relief. Signed components are blended
 # by the projected surface orientation in wound_fx, independent of focus.
 rows=[bytearray() for _ in range(6)]
 # Smooth the height, not the colour: subpixel flecks shouldn't turn into
 # bright noise when the wound crosses a scale or rotates into the light.
 heights=[[[sample(i,y,k)[8] for i in range(-3,131)] for y in range(-3,67)] for k in (0,1)]
 def depth(i,y,k):
  return sum(weight*(heights[k][y+3+r][i+2]+2*heights[k][y+3+r][i+3]+heights[k][y+3+r][i+4]) for r,weight in ((-1,1),(0,2),(1,1)))/16
 for y in range(64):
  for x in range(256):
   i=x%128;k=x//128
   data=sample(i,y,k)
   for j in [0,1]:rows[j].extend(tile(data,j))
   dx=(depth(i-2,y,k)-depth(i+2,y,k))*6
   dy=(depth(i,y-2,k)-depth(i,y+2,k))*6
   normal=(.86+dx*dx+dy*dy)**-.5
   mask=data[2]*(.29+.71*ease((data[0]+.09)/.20))*(.13+.87*ease((.45-data[0])/.26))
   glint=.67+.12*data[1]+.10*data[5]
   for j,l in enumerate((dx,-dx,dy,-dy),2):
    s=l*normal
    if s>0:rgb=(255,224,185);strength=glint*(.36*s+.56*s*s*s)
    else:rgb=(13,6,13);strength=-.78*s
    rows[j].extend((*rgb,round(255*min(1,mask*strength))))
 out=b''.join(rows)
 assert len(out)==256*384*4
 return out
def plume(x,y,k):
 # Vary lobe spacing, contour and falloff independently of camera orientation.
 shapes=(
  ((-.35,-.14,.31,.40),(.06,.04,.40,.48),(.49,.21,.24,.23),(-.08,-.42,.23,.20)),
  ((-.45,.23,.22,.28),(-.16,-.08,.27,.42),(.17,-.36,.29,.24),(.43,-.08,.25,.19),(.24,.29,.18,.21)),
  ((-.46,-.23,.26,.20),(-.16,.08,.33,.32),(.13,.26,.27,.32),(.47,-.11,.26,.42)),
  ((-.49,.05,.24,.29),(-.17,-.28,.24,.34),(.08,.13,.25,.49),(.41,.05,.22,.26),(.51,-.34,.16,.17)))
 u=(x-63.5)/63.5;v=(y-31.5)/31.5
 a=u+.049*sin(v*10+k)+.017*sin(27*v-6*u)
 b=v+.081*sin(14*u+3*k+v)+.04*sin(29*u+6*v)
 lobes=sum(exp(-1.65*(((a-i)/r)**2+((b-j)/s)**2)) for i,j,r,s in shapes[k])
 turbulence=.56+.21*sin(17*a-7*b)+.16*sin(31*b+9*a+k)+.07*sin(49*a-23*b)
 mist=exp(-3.8*u*u-3.25*v*v)
 hot=ease((lobes+.35*turbulence-.54)/.81)
 alpha=min(1,lobes*(.66+.54*turbulence)+mist*.56)
 alpha*=ease((1-abs(u))/.21)*ease((1-abs(v))/.29)
 return (round(224+31*min(1,lobes)),round(6+53*hot),round(14+6*hot),round(255*alpha))
def cloud(x,y,k):
 # Broad light in the skin, with subclusters that leave some surface exposed.
 shapes=(
  ((-.18,.21,.49,.46),(.03,-.12,.34,.43),(.30,-.35,.20,.23),(-.33,-.27,.19,.22)),
  ((-.47,.21,.23,.28),(-.13,.04,.37,.26),(.25,-.15,.33,.21),(.52,-.41,.19,.23)),
  ((-.35,-.23,.36,.35),(-.02,-.05,.25,.29),(.29,.39,.26,.30),(.38,-.32,.22,.23)),
  ((-.42,.28,.21,.26),(-.12,.22,.23,.28),(.06,-.07,.23,.47),(.32,.05,.26,.28),(.18,-.49,.21,.19)))
 u=(x-63.5)/63.5;v=(y-31.5)/31.5
 a=u+.042*sin(9*v+k)+.026*sin(16*v-5*u)
 b=v+.048*sin(11*u+2*v+k)+.022*sin(21*u-5*v)
 fine=.42*sin(33*a-14*b)+.33*sin(48*b+18*a+k)+.25*sin(78*a+44*b)
 light=sum(exp(-1.4*(((a-i)/r)**2+((b-j)/s)**2)) for i,j,r,s in shapes[k])
 # Keep the diffuse lobe transparent and break up the uniform oval perimeter.
 veins=.48*sin(17*a+11*b+2*sin(13*b))+.32*sin(21*b-22*a+k)+.2*fine
 body=.47*exp(-3.4*a*a-3*b*b)+light*(.64+.15*fine+.16*veins)
 body*=.92+.16*veins
 hot=ease((body-.35)*.94)
 fade=ease((1-abs(u))/.24)*ease((1-abs(v))/.24)
 return (round(249+6*hot),round(42+58*hot),round(31+34*hot),round(255*fade*min(.83,body)))
def glint(x,y):
 d=((x-31.5)**2+(y-31.5)**2)/31.5**2
 core=exp(-12*d)
 return (255,round(84+155*core),round(66+135*core),round(255*min(1,1.02*exp(-15*d)+.51*exp(-4.8*d))))
def full():
 data=atlas()+bytes(c for y in range(128) for x in range(256)
                   for c in plume(x%128,y%64,2*(y//64)+x//128))
 assert len(data)==256*512*4
 data+=bytes(c for y in range(128) for x in range(256)
             for c in cloud(x%128,y%64,2*(y//64)+x//128))
 data+=bytes(c for y in range(64) for x in range(256) for c in glint(x%64,y))
 assert len(data)==256*704*4
 return data
if __name__=='__main__':(Path(__file__).resolve().parents[1]/'integration/src/scar299.rgba').write_bytes(full())
