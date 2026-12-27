"""Names the sounds in a UC_SOUNDS log by the game's wave banks: sounds.py LOG [--from S] [--to S] [--find BANK[:ENTRY]] [--quiet DB]
a line a sound: start, length, bank:entry, peak in dBFS. BANK:ENTRY is the wave's place in its .xwb; cues are not resolved"""
import glob,os,re,struct,sys,math
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from paths import R
def fnv(b):
    s=2166136261
    for x in b: s=((s^x)*16777619)&0xffffffff
    return s
def waves(p):
    """(entry, offset, bytes, format) of a version 3 Xbox wave bank"""
    with open(p,"rb") as f:
        h=f.read(0x28)
        if h[:4]!=b"WBND": return []
        seg=struct.unpack_from("<8I",h,8); f.seek(seg[0]); d=f.read(seg[1]); flags,n=struct.unpack_from("<II",d); size,_,align,fmt=struct.unpack_from("<IIII",d,24); f.seek(seg[2]); e=f.read(seg[3]); base,total=seg[6],seg[7]; r=[]
        if flags&0x20000:
            v=struct.unpack("<%dI"%n,e[:4*n]); at=[(x&0x1fffff)*align for x in v]+[total]
            r=[(i,base+at[i],at[i+1]-at[i]-(v[i]>>21),fmt) for i in range(n)]
        else:
            for i in range(n): w=struct.unpack_from("<4I",e,i*size); r.append((i,base+w[2],w[3],w[1]))
    return r
def names():
    k={}
    for p in glob.glob(R+"port/assets/Sounds/*.xwb"):
        with open(p,"rb") as f:
            for i,at,n,_ in waves(p): f.seek(at); k.setdefault((fnv(f.read(min(n,256)))),[]).append((os.path.basename(p)[:-4],i,n))
    return k
def read(p):
    k=names(); out=[]
    for l in open(p):
        w=l.split(); 
        if len(w)<20: continue
        d=dict(zip(w[4::2],w[5::2])); s=k.get(int(d["sum"],16),[]); est=int(d["frames"])/48000*int(d["rate"])*int(d["ch"])*36/64  # of ADPCM played to its end: a stream's bytes are its packets'
        s=sorted(s,key=lambda x:min(abs(x[2]-int(d["bytes"])),abs(x[2]-est)))
        out.append((float(w[0]),float(w[1]),w[2],w[3],"%s:%d"%s[0][:2] if s else "?",d))
    return sorted(out,key=lambda x:x[0])
if __name__=="__main__":
    g=lambda n,d: sys.argv[sys.argv.index(n)+1] if n in sys.argv else d
    for a,b,kind,how,name,d in read(sys.argv[1]):
        if float(g("--from",0))<=a<=float(g("--to",1e9)) and g("--find","") in name:
            pk=float(d["peak"]); print("%8.2f %6.2f s %-6s %-7s %-22s %6.1f dB  gain %s volume %s %s frames %s of %s bytes, %s Hz"%(a,b-a,kind,how,name,20*math.log10(pk+1e-9),d["gain"],d["volume"],"3D" if d["3d"]=="1" else "2D",d["frames"],d["bytes"],d["rate"]))
