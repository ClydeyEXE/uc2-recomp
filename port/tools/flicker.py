"""Finds pixels that flash for one or two frames in a UC_BURST capture. python -I flicker.py FOLDER
A flash: the frame differs from both neighbours, which agree with each other. Movement does not do that."""
import os,sys
import numpy as np
from PIL import Image
d=sys.argv[1]; p=d+"/frames.raw"; w,h,fmt,n=np.fromfile(p,np.uint32,4)
a=np.memmap(p,np.uint8,"r",16); n=min(int(n),a.size//(int(w)*int(h)*4)); a=a[:n*int(w)*int(h)*4].reshape(n,h,w,4)[...,:3]
rgb=(lambda x:x[...,::-1]) if fmt in(87,88,91) else (lambda x:x)
total=np.zeros((h,w),np.int32); worst=[]; blob=[]
g=[a[i].astype(np.int16) for i in range(3)]
for i in range(1,n-2):
    nx=a[i+2].astype(np.int16)
    one=(np.abs(g[1]-g[0]).max(2)>40)&(np.abs(g[1]-g[2]).max(2)>40)&(np.abs(g[0]-g[2]).max(2)<12)
    two=(np.abs(g[1]-g[0]).max(2)>40)&(np.abs(g[2]-nx).max(2)>40)&(np.abs(g[0]-nx).max(2)<12)
    m=one|two; total+=m; blob.append((int((m[:h//8*8,:w//8*8].reshape(h//8,8,w//8,8).mean((1,3))>.5).sum()),i)); worst.append((int(m.sum()),i)); g=[g[1],g[2],nx]
same=sum(np.array_equal(a[i],a[i+1]) for i in range(n-1))
c=sorted(worst,reverse=True); print("frames",n,"identical neighbours",same,"flash pixels per frame: median",int(np.median([x for x,_ in worst])),"worst",c[:6],"pixels flashing 3+ times",int((total>=3).sum()))
Image.fromarray(np.clip(total*24,0,255).astype(np.uint8)).save(d+"/heat.png")
i=c[0][1]; Image.fromarray(np.concatenate([rgb(a[k]) for k in(i-1,i,i+1)],1)).resize((int(w)*3//2,int(h)//2)).save(d+"/worst.png"); print("worst at",i)
print("solid 8x8 blocks that flashed (a mesh gone for a frame):",sorted(blob,reverse=True)[:4])
