"""Consecutive frames of a UC_BURST capture side by side. python -I strip.py FOLDER first count [x y w h]"""
import sys
import numpy as np
from PIL import Image
d=sys.argv[1]; i,c=int(sys.argv[2]),int(sys.argv[3]); p=d+"/frames.raw"; w,h,f,n=map(int,np.fromfile(p,np.uint32,4)); a=np.memmap(p,np.uint8,"r",16).reshape(-1,h,w,4)
x,y,cw,ch=map(int,sys.argv[4:8]) if len(sys.argv)>7 else (0,0,w,h)
t=[Image.fromarray(np.ascontiguousarray(a[k][y:y+ch,x:x+cw,:3][...,::-1] if f in(87,88,91) else a[k][y:y+ch,x:x+cw,:3])) for k in range(i,i+c)]
s=min(1.0,640/cw); z=(int(cw*s),int(ch*s)); cols=3; im=Image.new("RGB",(cols*z[0],((c+cols-1)//cols)*z[1]))
[im.paste(q.resize(z),((j%cols)*z[0],(j//cols)*z[1])) for j,q in enumerate(t)]; im.save(d+"/strip.png")
