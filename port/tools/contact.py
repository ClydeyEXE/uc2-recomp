"""One sheet of many small pictures: contact.py OUT.png COLUMNS file ..."""
import sys,os
from PIL import Image,ImageDraw
out,c=sys.argv[1],int(sys.argv[2]); f=sys.argv[3:]; w=1900//c; h=w*9//16
s=Image.new("RGB",(w*c,h*-(-len(f)//c))); d=ImageDraw.Draw(s)
for i,p in enumerate(f): s.paste(Image.open(p).convert("RGB").resize((w,h)),(i%c*w,i//c*h)); d.text((i%c*w+3,i//c*h+2),os.path.basename(p)[:-4],fill=(255,255,0))
s.save(out)
