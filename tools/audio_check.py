"""Measure RECOMP_AUDIO_WAV captures (#5).

    python -I tools/audio_check.py balance <wav> [--window 10]
        Per window: left and right RMS, their difference, L/R correlation and clipped samples.
    python -I tools/audio_check.py ir <wav>
        For a capture made with RECOMP_APU_REVERB=wet and RECOMP_APU_REVERB_PING=4, in a stretch with nothing
        on the reverb send (the menus): averages the 4 s that follow each ping and reports RT60 (broadband
        and by band), the wet energy against the unit ping, the L/R correlation of the tail and the first
        reflection's delay. The Generic preset should give about 1.49 s (1.24 s near 5 kHz) and -8 dB.
    python -I tools/audio_check.py clip <wav> <out.wav> <start s> <length s>
        Cuts a clip, for A/B listening.
"""
import argparse
import wave

import numpy as np


def read(path):
    w = wave.open(path)
    fs, ch, n = w.getframerate(), w.getnchannels(), w.getnframes()
    a = np.frombuffer(w.readframes(n), dtype=np.int16).reshape(-1, ch).astype(np.float64) / 32768.0
    return fs, a


def db(e):
    return 10 * np.log10(e + 1e-30)


def balance(args):
    fs, a = read(args.wav)
    print("%s: %.1f s" % (args.wav, len(a) / fs))
    win = int(args.window * fs)
    for s in range(0, len(a), win):
        b = a[s:s + win]
        el, er = (b ** 2).mean(0)
        corr = (b[:, 0] * b[:, 1]).mean() / np.sqrt(el * er + 1e-30)
        clipped = int((np.abs(b) >= 32767 / 32768.0).sum())
        print("  %5.0f s  L %6.1f  R %6.1f  L-R %5.1f dB  corr %5.2f  clipped %d"
              % (s / fs, db(el), db(er), db(el) - db(er), corr, clipped))


def band(x, fs, lo, hi):
    # Gaussian on log frequency, zero-padded so the filter cannot wrap the tail round to the start.
    n = len(x) * 2
    f = np.fft.rfftfreq(n, 1 / fs)
    g = np.exp(-0.5 * ((np.log(np.maximum(f, 1)) - np.log(np.sqrt(lo * hi))) / (np.log(hi / lo) / 2)) ** 2)
    return np.fft.irfft(np.fft.rfft(x, n=n) * g, n=n)[:len(x)]


def rt60(x, fs):
    # Slope of the 50 ms energy envelope between 5 and 35 dB below its peak.
    ts = np.arange(0.0, 2.5, 0.05)
    env = np.array([db((x[int(t * fs):int((t + 0.05) * fs)] ** 2).mean()) for t in ts])
    pk = env.max()
    sel = (env < pk - 5) & (env > pk - 35) & (ts > ts[env.argmax()]) & (env > -100)
    if sel.sum() < 4:
        return float("nan")
    return -60 / np.polyfit(ts[sel], env[sel], 1)[0]


def ir(args):
    fs, a = read(args.wav)
    period = 4 * fs
    m = np.abs(a).sum(1)
    thr = 10 ** (-80 / 20)
    onsets, i = [], 0
    while i < len(m):
        quiet = m[max(0, i - fs // 2):i].max(initial=0) < thr
        if m[i] > thr and (quiet or (onsets and i - onsets[-1] >= period - 50)):
            onsets.append(i)
            i += period - 200
            continue
        i += 1
    segs = []
    for o in onsets:
        s = a[o:o + period]
        if len(s) < period:
            break
        # nothing but the ping in it: the energy falls until it reaches digital silence
        e = [(s[k:k + fs // 10] ** 2).mean() for k in range(0, 2 * fs, fs // 10)]
        if all(e[k + 3] < e[k] or e[k] < 1e-12 for k in range(len(e) - 3)):
            segs.append(s)
    print("%s: %d pings, %d clean (spacing %s s)" % (args.wav, len(onsets), len(segs),
          " ".join("%.2f" % d for d in np.diff(onsets[:6]) / fs)))
    if not segs:
        return
    r = np.mean(segs, 0)
    mono = r.sum(1)
    print("  RT60 broadband %.2f s" % rt60(mono, fs))
    for lo, hi in ((250, 1000), (1000, 2000), (4000, 6000)):
        print("  RT60 %4d-%4d Hz %.2f s" % (lo, hi, rt60(band(mono, fs, lo, hi), fs)))
    e = (r ** 2).sum(0)
    print("  wet energy re the ping: L %.1f dB, R %.1f dB" % (db(e[0]), db(e[1])))
    tail = r[int(0.05 * fs):]
    print("  L/R correlation of the tail %.2f"
          % (np.dot(tail[:, 0], tail[:, 1]) / np.sqrt(np.dot(tail[:, 0], tail[:, 0]) * np.dot(tail[:, 1], tail[:, 1]))))
    print("  peak %.1f dBFS" % (20 * np.log10(np.abs(r).max())))


def clip(args):
    w = wave.open(args.wav)
    fs = w.getframerate()
    w.setpos(int(args.start * fs))
    data = w.readframes(int(args.length * fs))
    o = wave.open(args.out, "wb")
    o.setnchannels(w.getnchannels())
    o.setsampwidth(w.getsampwidth())
    o.setframerate(fs)
    o.writeframes(data)
    o.close()
    print(args.out)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="cmd", required=True)
    b = sub.add_parser("balance")
    b.add_argument("wav")
    b.add_argument("--window", type=float, default=10.0)
    b.set_defaults(fn=balance)
    i = sub.add_parser("ir")
    i.add_argument("wav")
    i.set_defaults(fn=ir)
    c = sub.add_parser("clip")
    c.add_argument("wav")
    c.add_argument("out")
    c.add_argument("start", type=float)
    c.add_argument("length", type=float)
    c.set_defaults(fn=clip)
    args = p.parse_args()
    args.fn(args)


if __name__ == "__main__":
    main()
