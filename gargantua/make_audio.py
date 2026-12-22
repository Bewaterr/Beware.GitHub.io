#!/usr/bin/env python3
"""Original score and English narration for the 30-second short.

The music is newly synthesized. It is not the Interstellar soundtrack,
and the spoken lines are not Professor Brand's film dialogue.
"""
import math
import os
import subprocess
import wave

import numpy as np

SR = 48000
DUR = 30.0
N = int(SR * DUR)
OUT_DIR = "/tmp/gargantua"
os.makedirs(OUT_DIR, exist_ok=True)


def env_adsr(n, a, d, s, r):
    t = np.arange(n) / SR
    attack = np.clip(t / max(a, 1e-4), 0, 1)
    decay = np.where(t < a, 1.0, s + (1 - s) * np.clip(1 - (t - a) / max(d, 1e-4), 0, 1))
    release_start = max(0.0, n / SR - r)
    release = np.clip((n / SR - t) / max(r, 1e-4), 0, 1)
    return attack * decay * np.where(t > release_start, release, 1.0)


def tone(freq, n, kind="sine"):
    t = np.arange(n) / SR
    if kind == "sine":
        return np.sin(2 * np.pi * freq * t)
    if kind == "organ":
        sig = np.zeros(n)
        for h, amp in ((1, 1.0), (2, 0.45), (3, 0.22), (4, 0.12), (6, 0.06), (8, 0.03)):
            sig += amp * np.sin(2 * np.pi * freq * h * t)
        return sig
    # soft string: few detuned partials
    sig = np.zeros(n)
    for det, amp in ((0.0, 1.0), (0.7, 0.55), (-0.6, 0.5)):
        f = freq * (2 ** (det / 1200))
        sig += amp * np.sin(2 * np.pi * f * t)
        sig += 0.25 * amp * np.sin(2 * np.pi * f * 2 * t)
    return sig


def place(buf, start, sig, gain=1.0):
    i0 = int(start * SR)
    i1 = min(len(buf), i0 + len(sig))
    if i0 >= len(buf) or i1 <= i0:
        return
    buf[i0:i1] += sig[: i1 - i0] * gain


def midi(n):
    return 440.0 * (2 ** ((n - 69) / 12))


def build_score():
    left = np.zeros(N)
    right = np.zeros(N)

    # Low pedal, D minor color, original progression: D - Bb - F - C - D.
    chords = [
        (0.0, 7.5, [38, 45, 50, 53, 57]),
        (7.0, 7.5, [34, 41, 46, 50, 53]),
        (14.0, 7.0, [41, 48, 53, 57, 60]),
        (20.5, 6.0, [36, 43, 48, 52, 55]),
        (26.0, 4.2, [38, 45, 50, 57, 62]),
    ]
    for start, length, notes in chords:
        n = int(length * SR)
        e = env_adsr(n, 1.4, 1.2, 0.72, 1.8)
        for i, m in enumerate(notes):
            sig = tone(midi(m), n, "organ" if i < 2 else "string") * e
            pan = -0.35 + 0.7 * (i / max(1, len(notes) - 1))
            place(left, start, sig, 0.045 * (1 - pan))
            place(right, start, sig, 0.045 * (1 + pan))

    # Rising string line into the climax, original motif.
    motif = [62, 65, 69, 72, 74, 77, 81]
    for i, m in enumerate(motif):
        start = 8.0 + i * 1.55
        n = int(2.4 * SR)
        e = env_adsr(n, 0.35, 0.4, 0.7, 0.8)
        sig = tone(midi(m), n, "string") * e
        place(left, start, sig, 0.05)
        place(right, start + 0.03, sig, 0.055)

    # Climax cluster and pulse, 20s to 27s.
    for start, m, g in (
        (20.2, 50, 0.08),
        (20.2, 57, 0.06),
        (20.2, 62, 0.05),
        (22.4, 53, 0.08),
        (22.4, 60, 0.06),
        (22.4, 65, 0.05),
        (24.6, 57, 0.09),
        (24.6, 65, 0.07),
        (24.6, 69, 0.06),
        (26.4, 62, 0.08),
        (26.4, 69, 0.06),
        (26.4, 74, 0.05),
    ):
        n = int(2.6 * SR)
        e = env_adsr(n, 0.08, 0.5, 0.55, 1.1)
        sig = tone(midi(m), n, "organ") * e
        place(left, start, sig, g)
        place(right, start, sig, g * 0.92)

    # Soft timpani-like pulses under the climax.
    for start in (20.2, 21.4, 22.6, 23.8, 25.0, 26.2):
        n = int(0.7 * SR)
        t = np.arange(n) / SR
        boom = np.sin(2 * np.pi * 55 * t) * np.exp(-t * 6.5)
        boom += 0.4 * np.sin(2 * np.pi * 82 * t) * np.exp(-t * 8)
        place(left, start, boom, 0.22)
        place(right, start, boom, 0.22)

    # Fade in / out.
    fade_in = np.clip(np.arange(N) / (SR * 1.2), 0, 1)
    fade_out = np.clip((N - np.arange(N)) / (SR * 1.6), 0, 1)
    left *= fade_in * fade_out
    right *= fade_in * fade_out

    peak = max(np.max(np.abs(left)), np.max(np.abs(right)), 1e-6)
    left = left / peak * 0.72
    right = right / peak * 0.72
    stereo = np.stack([left, right], axis=1)
    pcm = np.clip(stereo * 32767, -32767, 32767).astype(np.int16)
    path = os.path.join(OUT_DIR, "score.wav")
    with wave.open(path, "wb") as wf:
        wf.setnchannels(2)
        wf.setsampwidth(2)
        wf.setframerate(SR)
        wf.writeframes(pcm.tobytes())
    return path


LINES = [
    (4.2, "The horizon does not hurry. We do."),
    (10.0, "Every minute we remain, the world we left grows older."),
    (16.4, "If light can bend around the dark, so can a promise."),
    (22.6, "Hold the ring steady. The way home is on the far side of fear."),
]


def speak_line(text, path):
    subprocess.check_call(["flite", "-voice", "slt", "-t", text, path])


def build_voice():
    voice = np.zeros(N)
    for i, (start, text) in enumerate(LINES):
        raw = os.path.join(OUT_DIR, f"line{i}.wav")
        speak_line(text, raw)
        # Read flite wav (usually 16k or 8k mono).
        with wave.open(raw, "rb") as wf:
            ch = wf.getnchannels()
            sw = wf.getsampwidth()
            sr = wf.getframerate()
            frames = wf.readframes(wf.getnframes())
        data = np.frombuffer(frames, dtype=np.int16).astype(np.float64) / 32768.0
        if ch > 1:
            data = data.reshape(-1, ch).mean(axis=1)
        # Resample to 48k with linear interpolation.
        if sr != SR:
            x_old = np.linspace(0, 1, len(data), endpoint=False)
            n_new = int(len(data) * SR / sr)
            x_new = np.linspace(0, 1, n_new, endpoint=False)
            data = np.interp(x_new, x_old, data)
        # Slightly slower, lower delivery.
        data = data * np.hanning(len(data)) ** 0.15
        place(voice, start, data, 0.95)

    # Gentle presence filter via FFT-ish smoothing is overkill; keep dry and let ffmpeg add room.
    peak = max(np.max(np.abs(voice)), 1e-6)
    voice = voice / peak * 0.85
    pcm = np.clip(voice * 32767, -32767, 32767).astype(np.int16)
    path = os.path.join(OUT_DIR, "voice_dry.wav")
    with wave.open(path, "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(SR)
        wf.writeframes(pcm.tobytes())
    wet = os.path.join(OUT_DIR, "voice.wav")
    subprocess.check_call([
        "ffmpeg", "-y", "-loglevel", "error",
        "-i", path,
        "-af", "asetrate=48000*0.92,aresample=48000,atempo=1.087,highpass=f=90,lowpass=f=6500,aecho=0.7:0.6:40:0.18,volume=1.15",
        wet,
    ])
    return wet


def mix(score, voice):
    out = os.path.join(OUT_DIR, "mix.wav")
    subprocess.check_call([
        "ffmpeg", "-y", "-loglevel", "error",
        "-i", score, "-i", voice,
        "-filter_complex",
        "[1:a]aformat=channel_layouts=stereo,volume=1.05[v];"
        "[0:a]volume=0.78[m];"
        "[m][v]amix=inputs=2:duration=first:dropout_transition=0,alimiter=limit=0.95",
        "-t", "30",
        out,
    ])
    return out


if __name__ == "__main__":
    score = build_score()
    voice = build_voice()
    mix_path = mix(score, voice)
    print(mix_path)
