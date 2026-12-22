"""Contact sheet of a run's frames. python -I sheet.py RUNFOLDER [columns] [width]"""
import sys,glob,os
from PIL import Image,ImageDraw
f=sorted(glob.glob(sys.argv[1]+"/[0-9]*.png")); c=int(sys.argv[2]) if len(sys.argv)>2 else 5; w=int(sys.argv[3]) if len(sys.argv)>3 else 380
im=[Image.open(x).convert("RGB") for x in f]; h=max(int(w*i.height/i.width) for i in im); s=Image.new("RGB",(c*w,-(-len(f)//c)*h)); d=ImageDraw.Draw(s)
for i,(x,p) in enumerate(zip(im,f)): s.paste(x.resize((w,int(w*x.height/x.width))),(i%c*w,i//c*h)); d.text((i%c*w+4,i//c*h+4),os.path.basename(p)[:-4],fill=(255,255,0))
s.save(sys.argv[1]+"/sheet.png")
