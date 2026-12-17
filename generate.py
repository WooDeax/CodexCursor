from PIL import Image,ImageDraw
import struct,ctypes as c
from pathlib import Path

p=[(.00599,.15864)]
def curve(b,c,d):
 a=p[-1]
 for n in range(1,81):
  t=n/80;u=1-t
  p.append(tuple(u**3*a[j]+3*u*u*t*b[j]+3*u*t*t*c[j]+t**3*d[j] for j in (0,1)))
curve((-.02364,.06456),(.06169,-.02474),(.15158,.00627))
p.append((.87634,.25652))
curve((.97594,.29096),(.9834,.43547),(.88794,.48095))
p.extend([(.59343,.62108),(.45955,.92925)])
curve((.41611,1.02925),(.27801,1.02146),(.2451,.91717))
from PIL import ImageFilter
import math
K=8
roles=[32512,32513,32514,32515,32516,32631,32642,32643,32644,32645,32646,32648,32649,32650,32651,32671,32672]
def shape(r):
 im=Image.new('L',(256,256))
 d=ImageDraw.Draw(im)
 def pts(q):return [(round(x*K),round(y*K)) for x,y in q]
 def disk(x,y,a,fill=255):d.ellipse(pts([(x-a,y-a),(x+a,y+a)]),fill)
 def line(*q,w=2):
  d.line(pts(q),255,round(K*w),joint='curve')
  for x,y in q:disk(x,y,w/2)
 def poly(*q):d.polygon(pts(q),255)
 def arrow(s):poly(*[(2.2+x*26.56*s,2.2+y*25.28*s) for x,y in p])
 def wait(x,y,a):
  d.arc(pts([(x-a,y-a),(x+a,y+a)]),-64,230,255,round(2.4*K))
  disk(x+a*.78,y-a*.53,1.05)
 hot=(16,16)
 if r==32512:arrow(1);hot=(3,3)
 if r==32513:
  line((16,5),(16,27),w=2.5)
  for y,v in [(4,2),(28,-2)]:line((10,y),(13,y),(16,y+v),(19,y),(22,y))
 if r==32514:wait(16,16,12)
 if r==32515:
  for i,j in [(3,12),(20,29)]:
   line((i,16),(j,16));line((16,i),(16,j))
  disk(16,16,1.4)
 if r==32516:hot=(16,3);poly((16,3),(28,19),(20,17),(20,28),(12,28),(12,17),(4,19))
 if r==32631:
  hot=(4,28);poly((3,29),(5,21),(23,3),(29,9),(11,27))
  d.line(pts([(19,6),(26,13)]),0,13);d.line(pts([(5,20),(12,27)]),0,11)
 if 32642<=r<=32646:
  def axis(a):
   t=math.radians(a)
   def tr(x,y):return (16+x*math.cos(t)-y*math.sin(t),16+x*math.sin(t)+y*math.cos(t))
   l=11 if r==32646 else 12
   line(tr(-l,0),tr(l,0),w=2.7)
   for s in [-1,1]:line(tr(s*(l-4.6),-4.5),tr(s*l,0),tr(s*(l-4.6),4.5),w=2.7)
  axis({32642:45,32643:-45,32644:0,32645:90,32646:0}[r])
  if r==32646:axis(90)
 if r==32648:
  disk(16,16,12);disk(16,16,9,0);line((9,9),(23,23),w=2.8)
 if r==32649:
  hot=(11,4)
  poly((9,16),(25,16),(24,24),(21,29),(12,29),(4,18),(6,16),(10,19))
  for x,y in [(11,5),(16,12),(21,14),(25,16)]:line((x,y),(x,21),w=4.8)
  for x,y in [(13.5,11),(18.5,13),(23,15)]:d.line(pts([(x,y),(x,18)]),0,10)
 if r>=32650:
  hot=(3,3);arrow(.69)
  if r==32650:wait(23,22,6.6)
  if r==32651:
   line((19,17),(21,15),(25,15),(27,17),(27,20),(23,23),(23,24),w=2.7);disk(23,28,1.45)
  if r==32671:disk(23,19,6);poly((17,21),(29,21),(23,30));disk(23,19,2.3,0)
  if r==32672:disk(23,17,4);d.rounded_rectangle(pts([(16,23),(30,29)]),22,255)
 outline=im.filter(ImageFilter.MaxFilter(23))
 rgba=Image.new('RGBA',im.size,'white');rgba.putalpha(outline)
 rgba.paste((8,8,8,255),mask=im)
 return rgba,hot
shapes=[shape(r) for r in roles]
preview=Image.new('RGB',(780,222),'#91a7bb')
with open('Glyphs.dat','wb') as f:
 for n in (32,40,48,56,64,80,96,128):
  for i,(im,h) in enumerate(shapes):
   for state in range(2):
    k=round(n*(.576 if state else .7125))
    v=im.resize((k,k),Image.Resampling.LANCZOS)
    if n==48:preview.paste(v,(i%6*130+12+state*54,i//6*74+12+(48-k)//2),v)
    canvas=Image.new('RGBA',(n,n));canvas.paste(v)
    f.write(bytes(round(x*k/32) for x in h))
    f.write(canvas.convert('RGBa').tobytes('raw','BGRa'))
preview.save('Glyphs.png')
shapes[0][0].save('Glyphs.ico')
