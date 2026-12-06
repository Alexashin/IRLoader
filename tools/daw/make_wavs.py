"""Тестовые WAV для проверки в DAW: IR (48 кГц, стерео, float32) и входной сигнал (шум, 3 с)."""
import struct, random, math, sys, pathlib

def write_wav(path, frames, sr=48000):
    ch = len(frames)
    n = len(frames[0])
    data = b"".join(struct.pack("<%df" % ch, *[frames[c][i] for c in range(ch)]) for i in range(n))
    hdr = b"RIFF" + struct.pack("<I", 36 + len(data)) + b"WAVE" + b"fmt " + struct.pack("<IHHIIHH", 16, 3, ch, sr, sr * ch * 4, ch * 4, 32)
    hdr += b"data" + struct.pack("<I", len(data))
    pathlib.Path(path).write_bytes(hdr + data)

out = pathlib.Path(sys.argv[1]); out.mkdir(parents=True, exist_ok=True)
r = random.Random(1234)
n = 2400
ir_l = [0.0] * n; ir_r = [0.0] * n
ir_l[100] = 0.8; ir_r[160] = -0.6          # разные каналы, во втором отрицательный пик
for i in range(200, n):
    d = math.exp(-(i - 200) / 500.0)
    ir_l[i] += 0.2 * d * r.uniform(-1, 1)
    ir_r[i] += 0.2 * d * r.uniform(-1, 1)
write_wav(out / "ir.wav", [ir_l, ir_r])
sig = [0.25 * r.uniform(-1, 1) for _ in range(48000 * 3)]
write_wav(out / "input.wav", [sig, sig])
