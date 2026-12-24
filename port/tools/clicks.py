"""Finds audio glitches in a mix capture (UC_AUDIO, 6 channel float at 48 kHz): clicks.py FILE.. [--list N]
click: a jump the sound around it does not explain; gap: digital silence or a held value inside sound; over: above full scale
in the stereo fold, which the device clips"""
import sys,os
import numpy as np
SR=48000
def load(p):
    a=np.fromfile(p,np.float32); a=a[:len(a)//6*6].reshape(-1,6); k=.707
    return np.stack([a[:,0]+k*a[:,2]+k*a[:,4],a[:,1]+k*a[:,2]+k*a[:,5]],1)
def runs(m):  # start, length of each run of true
    d=np.diff(np.r_[0,m.astype(np.int8),0]); s=np.flatnonzero(d==1); return s,np.flatnonzero(d==-1)-s
def clicks(x):
    out=[]
    for c in range(2):
        d=np.abs(np.diff(x[:,c],2)); n=len(d)//256*256
        if not n: continue
        b=d[:n].reshape(-1,256); med=np.median(b,1); near=np.maximum.reduce([med,np.r_[med[1:],med[-1]],np.r_[med[0],med[:-1]]])
        hit=np.flatnonzero((b.max(1)>.05)&(b.max(1)>40*near+.02)); out+=[(int(i*256+b[i].argmax()),float(b[i].max()),float(near[i])) for i in hit]
    out.sort(); r=[]
    for h in out:
        if not r or h[0]-r[-1][0]>480: r.append(h)
    return r
def gaps(x):
    held=(np.abs(np.diff(x,axis=0)).max(1)==0); s,n=runs(held); r=[]
    for a,l in zip(s,n):
        if 24<=l<SR//2:
            q=x[max(a-960,0):a],x[a+l+1:a+l+961]
            if all(len(z) and np.sqrt((z**2).mean())>.003 for z in q): r.append((int(a),int(l)))
    return r
if __name__=="__main__":
    a=sys.argv[1:]; n=0
    if "--list" in a: i=a.index("--list"); n=int(a[i+1]); del a[i:i+2]
    for p in a:
        x=load(p)
        if len(x)<SR: print(p,"too short"); continue
        k,g=clicks(x),gaps(x); m=np.abs(x).max(1); s,l=runs(m>1)
        print("%-34s %4.0f s  clicks %d  gaps %d (%.0f ms)  over 0 dBFS %d samples in %d places, peak %.2f"%(p.split("runs/")[-1],len(x)/SR,len(k),len(g),sum(z for _,z in g)/48,int((m>1).sum()),len(np.unique(s//4800)),m.max()))
        for h in k[:n]: print("   click %.4f s  jump %.3f  around %.4f"%(h[0]/SR,h[1],h[2]))
        for h in g[:n]: print("   gap %.4f s  %.1f ms"%(h[0]/SR,h[1]/48))
