"""Reads a running port's guest memory. As a module: m=Mem(); m.r32(va). As a tool: mem.py HEXVA [WORDS]"""
import ctypes,struct,sys,os,re,subprocess
k=ctypes.WinDLL('kernel32',use_last_error=True)
k.OpenProcess.restype=ctypes.c_void_p; k.ReadProcessMemory.argtypes=[ctypes.c_void_p,ctypes.c_void_p,ctypes.c_void_p,ctypes.c_size_t,ctypes.c_void_p]
class Mem:
    def __init__(s,log=None):
        s.pid=int(re.search(r'ucc2_recomp\.exe\s+(\d+)',subprocess.run(['tasklist'],capture_output=True,text=True).stdout).group(1))
        here=os.path.dirname(os.path.abspath(__file__)); L=os.path.join(here,'../out/live/out.txt')
        g=re.search(r'guest base ([0-9A-Fa-f]+)',open(log or L,errors='replace').read()); s.base=int(g.group(1),16) if g else 1<<32; s.h=k.OpenProcess(0x10,False,s.pid)
    def rd(s,va,n):
        b=ctypes.create_string_buffer(n); return b.raw if k.ReadProcessMemory(s.h,s.base+va,b,n,None) else b''
    def r32(s,va):
        b=s.rd(va,4); return struct.unpack('<I',b)[0] if len(b)==4 else 0
    def words(s,va,n):
        b=s.rd(va,4*n); return struct.unpack('<%dI'%n,b) if b else ()
    def name(s,o):
        i=s.r32(o+0x24)
        if not 0<=i<s.r32(0x440564): return '?'
        return s.rd(s.r32(s.r32(0x440560)+4*i)+0xC,64).split(b'\0')[0].decode('latin1')
    def cls(s,o): return s.name(s.r32(o+0x28))
if __name__=='__main__':
    m=Mem(); va=int(sys.argv[1],16); n=int(sys.argv[2]) if len(sys.argv)>2 else 32
    for i in range(0,n,4): print('%08X '%(va+i*4)+' '.join('%08X'%x for x in m.words(va+i*4,4)))
