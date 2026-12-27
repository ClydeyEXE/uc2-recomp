"""Photographs the port's own pages for cut-off or overlapping text, in the copies' languages: languages.py settings|setup|story COPY ..
(setups.py copy NAME language=1..5 menu_animations=2, width=960 for 4:3), four at a time -> port/out/runs/lang_WHAT_COPY.png. settings: every page of Recomp
Settings, then the hint of each of its rows; setup: Instant Action by mouse up to the match; story: with a controller through a tournament's pages, for copies with a saved story"""
import os,sys,time,subprocess
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from paths import B; import drive_match as D
from PIL import Image
from concurrent.futures import ThreadPoolExecutor
A,BB,DOWN,START="100","200","2","10"
def run(what,name):
    c=B+"x/"+name+"/"; n=0; V=[]; w=lambda f,t: open(c+f,"w").write(t); shape=[4/3]
    w("pad.txt","0"); w("ptr.txt","-1 -1 0"); log=open(c+"out.txt","w")
    p=subprocess.Popen([c+"ucc2_recomp.exe"],cwd=c,stdout=log,stderr=subprocess.STDOUT,env=dict(os.environ,UC_LOG="1",UC_POINTER=c+"ptr.txt",UC_KEYS_ANY="1",UC_PAD=c+"pad.txt"))
    def grab(): return D.grab_window(D.find_window(p.pid),shape[0]).convert("RGB")
    def look(k=640):
        im=grab(); return im.resize((round(480*im.width/im.height),480)).point(lambda v:min(255,int((v/255)**.6*255)))
    def pad(v,after=.45): w("pad.txt",v); time.sleep(.12); w("pad.txt","0"); time.sleep(after)
    def click(x,y,after=1.1):
        nonlocal n
        W=480*shape[0]; X=(x+(W-640)/2)/W; w("ptr.txt","%.5f %.5f %d"%(X-.004,y/480,n)); time.sleep(.12); n+=1; w("ptr.txt","%.5f %.5f %d"%(X,y/480,n)); time.sleep(after)
    def rows(k):  # the page, then each row's hint line, two beside each other
        H=[]
        for i in range(k):
            im=look(); H.append(im.crop((0,392,im.width,424)))
            if i==0: V.append(im)
            if i<k-1: pad(DOWN,.2)
        s=Image.new("RGB",(H[0].width,32*len(H)))
        for i,h in enumerate(H): s.paste(h,(0,32*i))
        V.append(s)
    try:
        t=time.time()
        while time.time()-t<40 and "guest base" not in open(c+"out.txt",errors="replace").read(): time.sleep(.3)
        import ctypes; r=D.W.RECT(); time.sleep(4); D.u32.GetClientRect(D.find_window(p.pid),ctypes.byref(r)); shape[0]=r.right/r.bottom
        pad(START,1.2)
        if what=="settings":
            click(120,298,.9); click(120,299,.9); rows(4)  # leaves the hub's last row
            for at,k in ((3,3),(2,8),(1,7),(0,8+("NVIDIA" in open(c+"out.txt",errors="replace").read()))):
                for _ in range(4): pad("1",.15)
                for _ in range(at): pad(DOWN,.2)
                pad(A,.8); rows(k)
                if at==2:
                    for j in range(4):  # the key pages, from the last
                        pad(A,.8); rows(6); pad(BB,.8)
                        if j<3: pad("1",.3)
                pad(BB,.8)
        elif what=="setup":
            click(120,170)
            for _ in range(5): V.append(look()); click(540,411)
        elif what=="story":
            for v in (A,A,A,DOWN,A,A,A,A): pad(v,1.5); V.append(look())
        if p.poll() is not None: print(name,"ENDED",p.returncode)
    finally: p.poll() is None and p.kill()
    W=max(v.width for v in V); cols=2; H=[0]*cols; at=[]
    pair=[V[i:i+2] for i in range(0,len(V),2)] if what=="settings" else [[v] for v in V]
    for q in pair:
        k=H.index(min(H)); y=H[k]
        for v in q: at.append((v,k*W,y)); y+=v.height
        H[k]=y+6
    s=Image.new("RGB",(W*cols,max(H)))
    for v,x,y in at: s.paste(v,(x,y))
    o=B+"runs/lang_%s_%s.png"%(what,name); s.save(o); print(o)
if __name__=="__main__":
    with ThreadPoolExecutor(4) as e: list(e.map(lambda n:run(sys.argv[1],n),sys.argv[2:]))
