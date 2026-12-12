"""Adds a spoken voiceover to the video (RECORDING TOOL ONLY, not the game).

    python tools/record/voiceover.py VIDEO_IN VIDEO_OUT VOICE.onnx [--ffmpeg PATH] [--work DIR]

Reads the lines and start times from VOICEOVER_SCRIPT.md, speaks each one with Piper (an
offline voice, nothing leaves the PC), fits each line into its slot, and mixes the voice over
the game's sound, which dips while the voice speaks. The picture is copied unchanged.
"""
import argparse
import os
import re
import subprocess
import sys
import wave

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

# Spelled the way they should be said.
SAY = [
    (r"\bSt\. Agatha's", "Saint Agatha's"),
    (r"\bDMET 502\b", "D-MET five oh two"),
    (r"\bF([1-4])\b", r"F \1"),
    (r"\b2026\b", "twenty twenty-six"),
    (r"\bE\b", "E"),
    (r"\bI:", "I,"),
]


def lines():
    out = []
    with open(os.path.join(ROOT, "VOICEOVER_SCRIPT.md"), encoding="utf-8") as f:
        for row in f:
            m = re.match(r"\|\s*(\d+):(\d\d)\s*\|[^|]*\|\s*(.+?)\s*\|\s*$", row)
            if m:
                out.append((int(m.group(1)) * 60 + int(m.group(2)), m.group(3)))
    return out


def spoken(text):
    for a, b in SAY:
        text = re.sub(a, b, text)
    return text


def synth(model, text, path, length):
    r = subprocess.run([sys.executable, "-m", "piper", "-m", model, "-f", path, "--length-scale", str(length),
                        "--sentence-silence", "0.25"], input=text.encode("utf-8"), capture_output=True)
    if r.returncode:
        print(r.stderr.decode(errors="replace")); sys.exit(1)
    with wave.open(path) as w:
        return w.getnframes() / w.getframerate()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("video_in"); ap.add_argument("video_out"); ap.add_argument("model")
    ap.add_argument("--ffmpeg", default="ffmpeg"); ap.add_argument("--work", default="voice_work")
    ap.add_argument("--end", type=float, default=248.5, help="video length, seconds")
    a = ap.parse_args()
    os.makedirs(a.work, exist_ok=True)

    script = lines()
    clips = []
    for i, (start, text) in enumerate(script):
        slot = (script[i + 1][0] if i + 1 < len(script) else a.end) - start - 0.3
        path = os.path.join(a.work, f"line{i:02d}.wav")
        length = 1.0
        dur = synth(a.model, spoken(text), path, length)
        while dur > slot and length > 0.82:   # a little faster until it fits
            length = round(length - 0.06, 2)
            dur = synth(a.model, spoken(text), path, length)
        flag = "  <-- longer than its slot" if dur > slot else ""
        print(f"{start:4d}s  {dur:5.2f}s of {slot:5.2f}s  speed {1 / length:.2f}x{flag}  {text[:50]}")
        clips.append((start + 0.15, path))

    # Voice track: every line at its time. Game sound: ducked under the voice.
    inputs = ["-i", a.video_in]
    for _, p in clips:
        inputs += ["-i", p]
    parts = [f"[{k + 1}:a]aresample=48000,aformat=channel_layouts=stereo,adelay={int(t * 1000)}:all=1[v{k}]" for k, (t, _) in enumerate(clips)]
    mix = "".join(f"[v{k}]" for k in range(len(clips)))
    fc = ";".join(parts) + (
        f";{mix}amix=inputs={len(clips)}:normalize=0,volume=1.6,apad=whole_dur={a.end}[voice];"
        "[voice]asplit=2[vo][sc];"
        "[0:a][sc]sidechaincompress=threshold=0.02:ratio=8:attack=40:release=500[game];"
        "[game][vo]amix=inputs=2:normalize=0,alimiter=limit=0.95[out]")
    cmd = [a.ffmpeg, "-hide_banner", "-loglevel", "error", "-y", *inputs, "-filter_complex", fc,
           "-map", "0:v", "-map", "[out]", "-c:v", "copy", "-c:a", "aac", "-b:a", "192k",
           "-t", str(a.end), "-movflags", "+faststart", a.video_out]
    r = subprocess.run(cmd)
    sys.exit(r.returncode)


if __name__ == "__main__":
    main()
