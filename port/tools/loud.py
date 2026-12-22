"""Loudness and bass share after the match has started: new port run folder against a WAV of the current port.
python -I loud.py RUNFOLDER [current.wav] [from_second]"""
import sys,wave
import numpy as np
def rep(n,x,sr):
    b=sr*5; r=[20*np.log10(np.sqrt((x[i:i+b]**2).mean())+1e-9) for i in range(0,len(x)-b+1,b)]
    m=x.mean(1); f=np.abs(np.fft.rfft(m*np.hanning(len(m))))**2; q=np.fft.rfftfreq(len(m),1/sr); t=f.sum()
    print("%-8s %.0f s  rms %.4f  5 s windows dB %s  L-R %.1f dB  peak %.2f  share <100 %.0f%%  100-1k %.0f%%  >1k %.0f%%"%(n,len(x)/sr,np.sqrt((x**2).mean()),[round(float(v),1) for v in r],20*np.log10(x[:,0].std()/(x[:,1].std()+1e-9)),np.abs(x).max(),100*f[q<100].sum()/t,100*f[(q>=100)&(q<1000)].sum()/t,100*f[q>=1000].sum()/t))
s=float(sys.argv[3]) if len(sys.argv)>3 else 15
a=np.fromfile(sys.argv[1]+"/audio.f32",np.float32); a=a[:len(a)//6*6].reshape(-1,6); k=.707
rep("new",np.stack([a[:,0]+k*a[:,2]+k*a[:,4],a[:,1]+k*a[:,2]+k*a[:,5]],1)[int(s*48000):],48000)
if len(sys.argv)>2:
    w=wave.open(sys.argv[2]); n=w.getnframes(); x=np.frombuffer(w.readframes(n),np.int16 if w.getsampwidth()==2 else np.float32).astype(np.float64)
    x=x.reshape(-1,w.getnchannels())/(32768 if w.getsampwidth()==2 else 1); rep("current",x[int(s*w.getframerate()):],w.getframerate())
