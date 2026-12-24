"""How much of earlier play's shader stores a list covers: coverage.py LIST CACHE.. (starts out/x/m, a copy, with the list)"""
import struct,subprocess,sys,os,shutil,time
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from paths import B
def load(f):
    b=open(f,'rb').read(); at=0; r={}
    while at+32<=len(b): _,st,k,_,n,_=struct.unpack_from('<IIQQII',b,at); r[k]=chr(st); at+=32+n
    return r
d=B+"x/m/"; os.path.exists(d+"shaders.cache") and os.remove(d+"shaders.cache"); shutil.copy2(sys.argv[1],d+"shaders.list")
p=subprocess.Popen([d+"ucc2_recomp.exe"],cwd=d,stdout=open(B+"x/m.txt","w"),stderr=subprocess.STDOUT,env=dict(os.environ,UC_LOG="1")); t=time.time()
while time.time()-t<25 and "Shaders:" not in open(B+"x/m.txt",errors="replace").read(): time.sleep(.3)
time.sleep(1); p.kill(); p.wait(); print([l[l.find("Shaders:"):].strip() for l in open(B+"x/m.txt",errors="replace") if "Shaders:" in l]); m=load(d+"shaders.cache")
for f in sys.argv[2:]:
    r=load(f); x=[k for k in r if k not in m]; print(f[-40:],len(r),"covered",len(r)-len(x),"missing v",sum(r[k]=='v' for k in x),"p",sum(r[k]=='p' for k in x))
