"""Shader setups for shaders.list, recorded from runs of every map, and first starts measured. python -I setups.py ...
  copy NAME [key=value ...]   a copy of the build in out/x/NAME with its own cache and settings (settings.toml's keys)
  record NAME maps [secs]     tours the maps (A,B or n/N: every Nth) with that copy -> out/x/NAME/setups.bin
  merge OUT FILE..            one list of several, each setup once
  fill OUT FILE               adds every vertex program of the game, drawn yet or not, with the inputs it reads and those with one
                              or two more that the recorded draws use
  play NAME maps [secs]       tours them and says what was compiled in play and which frames were slow"""
import os,re,shutil,struct,subprocess,sys
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from paths import B,R,X
import numpy as np
C=lambda n:B+"x/"+n+"/"
def copy(n,sets):
    d=C(n); keep=d+"setups.bin"; os.makedirs(d,exist_ok=True)
    for f in os.listdir(d):
        if f!="setups.bin": (shutil.rmtree if os.path.isdir(d+f) else os.remove)(d+f)
    for f in ("ucc2_recomp.exe","ucc2_recomp.dll","dxcompiler.dll","dxil.dll","sdk_dir.txt"): shutil.copy2(X+f,d)
    if os.path.isdir(X+"hdd/E"): shutil.copytree(X+"hdd/E",d+"hdd/E")
    s=dict(display_mode="'windowed'",width="1280",height="720",render_percent="100",fps_cap="240",vsync="false",renderer="'d3d11'",skip_intros="true"); s.update(sets)
    open(d+"settings.toml","w").write("".join("%s = %s\n"%k for k in s.items()))
def maps(a):
    if "/" not in a: return a
    i,n=map(int,a.split("/")); f=sorted({re.sub(r"(_\w+)?\.LIN$","",f,flags=re.I) for f in os.listdir(R+"assets/XboxMaps") if f.split("-")[0] in("CTF","DM","OD")}); return ",".join(f[i::n])
def tour(n,m,secs,rec): return subprocess.run([sys.executable,"-I",R+"port/tools/tour.py","x_"+n,"--maps",maps(m),"--secs",secs],env=dict(os.environ,UC_X=C(n),**({"UC_SHADER_LIST":C(n)+"setups.bin"} if rec else {})),capture_output=True,text=True).stdout
def parts(b):
    at=16
    while at+8<=len(b):
        k,s=struct.unpack_from("<II",b,at); 
        if at+8+s>len(b): return
        yield k,b[at:at+8+s]; at+=8+s
def report(n):
    t=open(B+"runs/x_%s/out.txt"%n,errors="replace").read(); at=t.find("uc: console: open"); L=re.findall(r"compiled (\w+) (\w+) in ([\d.]+) ms",t[max(at,0):])
    f=np.fromfile(B+"runs/x_%s/frames.bin"%n); f=f[:len(f)//2*2].reshape(-1,2); f=f[f[:,0]>f[0,0]+12][:,1]
    print(n,"| compiled in play %d, %.0f ms, worst %.0f"%(len(L),sum(float(x[2]) for x in L),max([float(x[2]) for x in L] or [0])),"| frames %d"%len(f)," ".join(">%d ms: %d"%(k,(f>k).sum()) for k in(16,33,50,100)),"| worst",np.sort(f)[-6:].round(0).tolist())
    for l in re.findall(r"Shaders: .*",t): print("  ",l)
c,a=sys.argv[1],sys.argv[2:]
if c=="copy": copy(a[0],dict(x.split("=",1) for x in a[1:]))
if c in("record","play"): print(tour(a[0],a[1],a[2] if len(a)>2 else "20",c=="record")); report(a[0])
if c=="merge":
    seen=set(); out=b""; n={}
    for f in a[1:]:
        b=open(f,"rb").read(); out=out or b[:16]; assert b[:16]==out[:16],f
        for k,p in parts(b):
            if p not in seen: seen.add(p); out+=p; n[k]=n.get(k,0)+1
        print(f,"->",n)
    open(a[0],"wb").write(out)
if c=="fill":
    M=(1<<64)-1; k0=0x9E3779B97F4A7C15; k1=0xE7037ED1A0B428DB  # gpu::Hash
    def mix(x,y): return ((x*y)&M)^((x*y)>>64)
    def hashed(b,s=1469598103934665603^k0):
        for i in range(0,len(b)-15,16): x,y=struct.unpack_from("<QQ",b,i); s=mix(x^k1,y^s)
        return mix(s^k0,len(b)^k1)|1
    def reads(w):  # the input registers its instructions read
        m=0
        for j in range(0,len(w),4):
            t=w[j:j+4]; mac=(t[1]>>21)&15; ilu=(t[1]>>25)&7
            if mac and (t[2]>>26)&3==2 or mac in(2,4,5,6,7,8,9,10,11,12) and (t[2]>>11)&3==2 or (ilu or mac in(3,4)) and (t[3]>>28)&3==2: m|=1<<((t[1]>>9)&15)
        return m
    X={}
    for f in ("XboxVertexShaders/VertexShaders.xvs","default.xbe"):
        b=open(R+"assets/"+f,"rb").read(); i=b.find(b" ")
        while i>=0:
            q=i-1; n=b[q+2] if q>=0 and q+4<=len(b) and not b[q+3] else 0
            if 0<n<=136 and q+4+16*n<=len(b):
                p=b[q+4:q+4+16*n]; w=struct.unpack("<%dI"%(4*n),p)
                if w[-1]&1 and not any(w[4*j+3]&1 for j in range(n-1)) and not any(w[::4]): X[hashed(p)]=reads(w)
            i=b.find(b" ",i+1)
    b=open(a[1],"rb").read(); seen={p[8:] for k,p in parts(b) if k==1}; used={struct.unpack_from("<QQI",p)[2] for p in seen if any(p[:8])}; z=len(next(iter(seen)))-24; n=0
    more={q[2]&~X[q[0]] for q in (struct.unpack_from("<QQI",p) for p in seen) if q[0] in X and q[2]&X[q[0]]==X[q[0]]}
    for h,r in X.items():
        for m in {r}|{r|e for e in more if r|e in used}:
            p=struct.pack("<QQII",h,0,m,0)+bytes(z)
            if p not in seen: seen.add(p); b+=struct.pack("<II",1,len(p))+p; n+=1
    open(a[0],"wb").write(b); print(len(X),"programs,",n,"setups added")
