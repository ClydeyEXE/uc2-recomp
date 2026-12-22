"""The real pointer over a running game (live.py start --env UC_POINTER=): python -I pointer.py X Y [click], in the menus' 640x480 of a 16:9
window. Moves the mouse there, says whether Windows shows a pointer, and puts the mouse back"""
import ctypes,sys,time,os
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from paths import B
import drive_match as D
u=ctypes.windll.user32; W=D.W
class CI(ctypes.Structure): _fields_=[("cb",ctypes.c_uint),("flags",ctypes.c_uint),("h",ctypes.c_void_p),("p",W.POINT)]
def shown():
    c=CI(cb=ctypes.sizeof(CI)); u.GetCursorInfo(ctypes.byref(c)); return bool(c.flags&1) and bool(c.h)
h=D.find_window(int(open(B+"live/pid").read())); r=W.RECT(); u.GetClientRect(h,ctypes.byref(r)); was=W.POINT(); u.GetCursorPos(ctypes.byref(was))
if u.GetForegroundWindow()!=h: u.keybd_event(0x87,0,0,0); u.keybd_event(0x87,0,2,0); u.SetForegroundWindow(h); time.sleep(.4)
w=480*16/9; p=W.POINT(int((float(sys.argv[1])+(w-640)/2)/w*r.right),int(float(sys.argv[2])/480*r.bottom)); u.ClientToScreen(h,ctypes.byref(p))
if u.GetForegroundWindow()!=h: sys.exit("game not in front")
u.SetCursorPos(p.x-3,p.y); time.sleep(.05); u.mouse_event(1,3,0,0,0); time.sleep(.3); s=shown()
if "click" in sys.argv: u.mouse_event(2,0,0,0,0); time.sleep(.06); u.mouse_event(4,0,0,0,0); time.sleep(.1)
u.SetCursorPos(was.x,was.y); print("pointer","shown" if s else "hidden")
