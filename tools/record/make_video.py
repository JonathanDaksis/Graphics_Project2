"""Builds the submission video from a hospital_record take (RECORDING TOOL ONLY, not the game).

    python tools/record/make_video.py TAKE_DIR LOGO.png OUT.mp4 [--ffmpeg PATH]

TAKE_DIR holds gameplay.mp4, gameplay.wav and events.tsv (written by hospital_record).
The video is, in the order the brief asks for: university name and logo, course and semester,
project name, students' names, the gameplay (with captions instead of a voiceover, the keys
being pressed, the mouse clicks and every check the recorder made), thank you.
"""
import argparse
import os
import re
import subprocess
import sys

UNIVERSITY = "German University in Cairo"
COURSE = "DMET 502  Computer Graphics"
SEMESTER = "Winter 2026"
PROJECT = "Project 2  -  3D World Navigation"
GAME = "St. Agatha's Hospital"
STUDENTS = [("Jonathan Daksis", "62-41093"), ("Abdullah Ihab", "61-5714"), ("Mark Takla", "61-7323")]
CAPTIONS = False   # the captions (instead of a voiceover); off

W, H = 1280, 720
FONT = "Segoe UI"


def ts(t):
    t = max(0.0, t)
    h = int(t // 3600); m = int(t % 3600 // 60); s = t % 60
    return f"{h}:{m:02d}:{s:05.2f}"


def header(styles):
    return (
        "[Script Info]\nScriptType: v4.00+\nPlayResX: %d\nPlayResY: %d\nWrapStyle: 0\nScaledBorderAndShadow: yes\n\n"
        "[V4+ Styles]\nFormat: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, "
        "Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding\n"
        % (W, H) + "".join(styles) +
        "\n[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n"
    )


def style(name, size, colour="&H00FFFFFF", outline_colour="&H00000000", back="&H00000000", bold=0,
          border=1, outline=0, shadow=0, align=7, ml=0, mr=0, mv=0, font=FONT, spacing=0):
    return (f"Style: {name},{font},{size},{colour},&H000000FF,{outline_colour},{back},{bold},0,0,0,100,100,{spacing},0,"
            f"{border},{outline},{shadow},{align},{ml},{mr},{mv},1\n")


def ev(layer, a, b, st, text):
    return f"Dialogue: {layer},{ts(a)},{ts(b)},{st},,0,0,0,,{text}\n"


def rect(w, h):
    return f"m 0 0 l {w} 0 l {w} {h} l 0 {h}"


# ------------------------------------------------------------------ gameplay overlay
KEY_W, KEY_H = 30, 28
# Bottom-right keyboard: (label, x, y, width).
KEYS = {}
def _layout():
    x0, y0 = 1020, 598
    KEYS["W"] = ("W", x0 + 34, y0, KEY_W)
    for i, k in enumerate("ASD"):
        KEYS[k] = (k, x0 + i * 34, y0 + 32, KEY_W)
    ax = 1150
    KEYS["UP"] = ("↑", ax + 34, y0, KEY_W)
    for i, (k, lab) in enumerate([("LEFT", "←"), ("DOWN", "↓"), ("RIGHT", "→")]):
        KEYS[k] = (lab, ax + i * 34, y0 + 32, KEY_W)
    row = [("E", 30), ("H", 30), None, ("I", 30), ("O", 30), ("P", 30), ("L", 30), None, ("1", 30), ("2", 30), None,
           ("F1", 36), ("F2", 36), ("F3", 36), ("F4", 36)]
    x = 1256 - sum((k[1] + 4) if k else 10 for k in row) + 4
    for k in row:
        if k is None:
            x += 10; continue
        KEYS[k[0]] = (k[0], x, y0 + 72, k[1]); x += k[1] + 4
_layout()
KEY_LABELS = [("Walk", 1020, 577), ("Turn / look", 1150, 577)]

CURSOR = "m 0 0 l 0 18 l 4.5 14 l 7.5 21 l 10.5 20 l 7.5 13 l 13 13"
CIRCLE = "m -12 0 b -12 -16 12 -16 12 0 b 12 16 -12 16 -12 0"


def read_events(path):
    out = []
    with open(path, encoding="utf-8") as f:
        for line in f:
            parts = line.rstrip("\n").split("\t")
            if len(parts) >= 2:
                out.append((float(parts[0]), parts[1], parts[2:]))
    return out


def gameplay_ass(events, duration):
    s = header([
        style("Caption", 25, back="&H50000000", border=3, outline=12, align=1, ml=42, mr=470, mv=52),
        style("Section", 21, colour="&H00F0F0F0", back="&H64000000", bold=1, border=3, outline=8, align=7, ml=24, mv=74),
        style("Check", 18, colour="&H00FFFFFF", back="&H40206020", border=3, outline=7, align=9, mr=24, mv=74),
        style("CheckFail", 18, colour="&H00FFFFFF", back="&H402020A0", border=3, outline=7, align=9, mr=24, mv=74),
        style("Key", 15, colour="&H00F0F0F0", bold=1, align=5),
        style("KeyHint", 15, colour="&H00E0E0E0", outline_colour="&H00000000", back="&H80000000", border=1, outline=0, shadow=1.5, align=7),
        style("Draw", 10, align=7),
    ])
    # Section label: until the next section.
    sections = [(t, d[0]) for t, k, d in events if k == "section"]
    for i, (t, text) in enumerate(sections):
        end = sections[i + 1][0] if i + 1 < len(sections) else duration
        s += ev(1, t, end, "Section", re.sub(r"^(\d+) ", "\\1  ·  ", text))
    # Captions (bottom left); a new one ends the previous.
    caps = [(t, float(d[0]), d[1]) for t, k, d in events if k == "caption"]
    for i, (t, dur, text) in enumerate(caps if CAPTIONS else []):
        end = min(t + dur, caps[i + 1][0]) if i + 1 < len(caps) else t + dur
        s += ev(3, t, end, "Caption", "{\\fad(200,200)}" + text)
    # Checks (top right), stacked when they overlap.
    slots = []
    for t, k, d in events:
        if k != "check":
            continue
        ok = d[0] == "OK"
        text = re.sub(r" \((x|z) = [-0-9.]+\)", "", d[1])
        slot = 0
        while any(st <= t < en and sl == slot for st, en, sl in slots):
            slot += 1
        slots.append((t, t + 3.0, slot))
        y = 74 + slot * 34
        s += ev(4, t, t + 3.0, "Check" if ok else "CheckFail",
                "{\\fad(150,300)\\an9\\pos(1256,%d)}%s  %s" % (y, "PASS" if ok else "FAIL", text))

    # Keyboard: idle boxes and labels all the time, red while held / just pressed.
    for name, (lab, x, y, w) in KEYS.items():
        s += ev(0, 0, duration, "Draw", "{\\an7\\pos(%d,%d)\\1c&H202020&\\1a&H50&\\bord1\\3c&H808080&\\3a&H60&\\p1}%s" % (x, y, rect(w, KEY_H)))
        s += ev(2, 0, duration, "Key", "{\\an5\\pos(%d,%d)}%s" % (x + w // 2, y + KEY_H // 2, lab))
    for lab, x, y in KEY_LABELS:
        s += ev(2, 0, duration, "KeyHint", "{\\pos(%d,%d)}%s" % (x, y, lab))
    active = []   # (key, start, end)
    down = {}
    for t, k, d in events:
        if k == "down":
            down[d[0]] = t
        elif k == "up" and d[0] in down:
            active.append((d[0], down.pop(d[0]), t))
        elif k == "tap":
            active.append((d[0], t, t + 0.45))
    for key, a in down.items():
        active.append((key, a, duration))
    # Merge flickers (the autopilot taps arrows in short bursts).
    merged = []
    for key in KEYS:
        spans = sorted((a, b) for k, a, b in active if k == key)
        for a, b in spans:
            b = max(b, a + 0.12)
            if merged and merged[-1][0] == key and a - merged[-1][2] < 0.2:
                merged[-1] = (key, merged[-1][1], max(merged[-1][2], b))
            else:
                merged.append((key, a, b))
    for key, a, b in merged:
        lab, x, y, w = KEYS[key]
        s += ev(1, a, b, "Draw", "{\\an7\\pos(%d,%d)\\1c&H2830C8&\\bord1\\3c&H8090FF&\\p1}%s" % (x, y, rect(w, KEY_H)))

    # Mouse: the pointer glides to the button, clicks (ripple), then fades.
    pos = (W / 2, H / 2)
    cursor = [(t, float(d[0]), float(d[1]), float(d[2])) for t, k, d in events if k == "cursor"]
    for i, (t, x, y, travel) in enumerate(cursor):
        nxt = cursor[i + 1][0] if i + 1 < len(cursor) else duration
        start = t
        end = min(t + travel + 1.0, nxt)
        tr = int(travel * 1000)
        s += ev(6, start, end, "Draw", "{\\an7\\move(%d,%d,%d,%d,0,%d)\\1c&HFFFFFF&\\bord1.5\\3c&H000000&\\shad1\\fad(150,250)\\p1}%s"
                % (pos[0], pos[1], x, y + 4, tr, CURSOR))
        c = t + travel
        s += ev(5, c, c + 0.45, "Draw", "{\\an7\\pos(%d,%d)\\1a&HFF&\\bord2.5\\3c&H40D0FF&\\t(0,450,\\fscx260\\fscy260\\3a&HFF&)\\p1}%s"
                % (x, y + 4, CIRCLE))
        pos = (x, y + 4)
    return s


# ------------------------------------------------------------------ title cards
CARD_TIMES = [(0.0, 5.0), (5.0, 10.0), (10.0, 15.0), (15.0, 22.0)]
INTRO = 22.0
OUTRO = 5.0


def intro_ass():
    s = header([
        style("Big", 64, colour="&H00F4F4F4", bold=1, align=5),
        style("Mid", 38, colour="&H00D8D8D8", align=5),
        style("Small", 26, colour="&H00A8A8A8", align=5, spacing=3),
        style("Dark", 34, colour="&H00202020", align=5),
    ])
    f = "{\\fad(400,400)}"
    s += ev(0, 0.3, 5.0, "Dark", f + "{\\pos(640,560)}Faculty of Media Engineering and Technology")
    a, b = CARD_TIMES[1]
    s += ev(0, a, b, "Small", f + "{\\pos(640,270)}COURSE AND SEMESTER")
    s += ev(0, a, b, "Big", f + "{\\pos(640,350)}" + COURSE)
    s += ev(0, a, b, "Mid", f + "{\\pos(640,430)}" + SEMESTER)
    a, b = CARD_TIMES[2]
    s += ev(0, a, b, "Small", f + "{\\pos(640,250)}" + PROJECT.upper())
    s += ev(0, a, b, "Big", f + "{\\pos(640,345)\\fs78\\1c&HE8E8F0&}" + GAME)
    s += ev(0, a, b, "Mid", f + "{\\pos(640,440)}An abandoned hospital, in two scenes, with a horror mode")
    a, b = CARD_TIMES[3]
    s += ev(0, a, b, "Small", f + "{\\pos(640,220)}STUDENTS")
    for i, (n, sid) in enumerate(STUDENTS):
        y = 300 + i * 95
        s += ev(0, a, b, "Big", f + "{\\pos(640,%d)\\fs50}%s" % (y, n))
        s += ev(0, a, b, "Small", f + "{\\pos(640,%d)\\fs24}%s" % (y + 40, sid))
    return s


def outro_ass():
    s = header([style("Big", 76, colour="&H00F4F4F4", bold=1, align=5), style("Mid", 34, colour="&H00B8B8B8", align=5)])
    s += ev(0, 0.2, OUTRO, "Big", "{\\fad(500,600)\\pos(640,330)}Thank you")
    s += ev(0, 0.6, OUTRO, "Mid", "{\\fad(500,600)\\pos(640,420)}for watching")
    return s


def run(cmd, cwd):
    print("+", " ".join(cmd[:3]), "...")
    r = subprocess.run(cmd, cwd=cwd)
    if r.returncode:
        sys.exit(r.returncode)


def probe_duration(ffmpeg, path):
    r = subprocess.run([ffmpeg, "-hide_banner", "-i", path], capture_output=True, text=True)
    m = re.search(r"Duration: (\d+):(\d+):([\d.]+)", r.stderr)
    return int(m.group(1)) * 3600 + int(m.group(2)) * 60 + float(m.group(3))


def peak_db(ffmpeg, path):
    r = subprocess.run([ffmpeg, "-hide_banner", "-i", path, "-af", "volumedetect", "-f", "null", "-"], capture_output=True, text=True)
    m = re.search(r"max_volume: ([-\d.]+) dB", r.stderr)
    return float(m.group(1)) if m else 0.0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("take")
    ap.add_argument("logo")
    ap.add_argument("out")
    ap.add_argument("--ffmpeg", default="ffmpeg")
    a = ap.parse_args()
    take = os.path.abspath(a.take)
    ff = a.ffmpeg
    fonts = "fontsdir='C\\:/Windows/Fonts'"

    duration = probe_duration(ff, os.path.join(take, "gameplay.mp4"))
    events = read_events(os.path.join(take, "events.tsv"))
    for name, text in [("overlay.ass", gameplay_ass(events, duration)), ("intro.ass", intro_ass()), ("outro.ass", outro_ass())]:
        with open(os.path.join(take, name), "w", encoding="utf-8-sig") as f:
            f.write(text)
    gain = min(14.0, -1.5 - peak_db(ff, os.path.join(take, "gameplay.wav")))
    print(f"gameplay {duration:.1f} s, audio gain {gain:+.1f} dB")

    logo = os.path.abspath(a.logo).replace("\\", "/")
    fc = (
        # 1. University name and logo: white card.
        f"color=c=white:s={W}x{H}:r=30:d=5[w];"
        f"[1:v]scale=820:-1[logo];[w][logo]overlay=(W-w)/2:(H-h)/2-50:shortest=1,"
        f"fade=t=in:st=0:d=0.6,fade=t=out:st=4.5:d=0.5,format=yuv420p[c1];"
        # 2-4. Course, project, students: dark cards.
        f"color=c=0x0d1014:s={W}x{H}:r=30:d={INTRO - 5}[dk];"
        f"[c1][dk]concat=n=2:v=1:a=0,subtitles=intro.ass:{fonts},format=yuv420p[intro];"
        # 5. Gameplay with the overlay.
        f"[0:v]subtitles=overlay.ass:{fonts},fade=t=in:st=0:d=0.5,fade=t=out:st={duration - 0.7:.2f}:d=0.7,format=yuv420p[game];"
        f"[2:a]volume={gain:.1f}dB,afade=t=in:st=0:d=0.5,afade=t=out:st={duration - 0.7:.2f}:d=0.7,"
        f"apad=whole_dur={duration:.3f},atrim=0:{duration:.3f}[gamea];"
        # 6. Thank you.
        f"color=c=0x0d1014:s={W}x{H}:r=30:d={OUTRO},subtitles=outro.ass:{fonts},format=yuv420p[outro];"
        f"anullsrc=r=48000:cl=stereo,atrim=0:{INTRO}[ia];anullsrc=r=48000:cl=stereo,atrim=0:{OUTRO}[oa];"
        f"[intro][ia][game][gamea][outro][oa]concat=n=3:v=1:a=1[v][a]"
    )
    cmd = [ff, "-hide_banner", "-loglevel", "error", "-stats", "-y",
           "-i", "gameplay.mp4", "-loop", "1", "-i", logo, "-i", "gameplay.wav",
           "-filter_complex", fc, "-map", "[v]", "-map", "[a]",
           "-c:v", "libx264", "-preset", "medium", "-crf", "18", "-pix_fmt", "yuv420p",
           "-c:a", "aac", "-b:a", "192k", "-movflags", "+faststart", os.path.abspath(a.out)]
    run(cmd, take)
    print("wrote", os.path.abspath(a.out), f"({INTRO + duration + OUTRO:.1f} s)")


if __name__ == "__main__":
    main()
