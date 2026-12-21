#!/usr/bin/env python3
"""
ORRERY -- by Synth Centric
Drives the real Playdate Simulator headless through the full walkthrough
(boot -> title -> first-run cards -> PLAY -> crank -> record -> TANK -> ALBUM
-> SLOTS -> SETTINGS -> About -> quit -> relaunch and resume), saving the LCD
at each step to build/simulator/ and, with --video, recording the screen and sound
to build/simulator/orrery_sim.mp4.

    DISPLAY=:99 python3 tools/sim_walk.py [--video]

Needs: Xvfb on :99 (1280 x 900), PulseAudio with a null sink "rec" as the
default sink, xdotool, ImageMagick, ffmpeg, the SDK (PLAYDATE_SDK_PATH) and
`make` run first.  Adapted from ETCH CRANK's tools/sim_drive.py and
sim_video.py; click positions are the Simulator 3.1.2 window's.
"""
import math, os, subprocess, sys, time

SDK = os.environ.get("PLAYDATE_SDK_PATH", "/opt/pd/PlaydateSDK-3.1.2")
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "build", "simulator")
PDX = os.path.join(ROOT, "ORRERY.pdx")
LCD = (417, 140, 400, 240)            # the Simulator's 1x LCD on screen
VIDEO = "--video" in sys.argv
os.makedirs(OUT, exist_ok=True)

def sh(*a): subprocess.run([str(x) for x in a], check=False)
def click(x, y): sh("xdotool", "mousemove", x, y, "click", "1")
def focus(): click(1100, 450)
def shot(name):
    if "--no-shots" in sys.argv: return
    x, y, w, h = LCD
    sh("import", "-window", "root", "-crop", "%dx%d+%d+%d" % (w, h, x, y), "+repage",
       os.path.join(OUT, name + ".png"))
    log("shot " + name)
t0 = time.time()
def log(s): print("%6.1f s  %s" % (time.time() - t0, s), flush=True)

KEY = {"A": "s", "B": "a", "U": "Up", "D": "Down", "L": "Left", "R": "Right"}
def tap(b, after=0.25):
    focus(); sh("xdotool", "keydown", KEY[b]); time.sleep(0.12); sh("xdotool", "keyup", KEY[b]); time.sleep(after)
def hold(b, secs=0.8, after=0.3):
    focus(); sh("xdotool", "keydown", KEY[b]); time.sleep(secs); sh("xdotool", "keyup", KEY[b]); time.sleep(after)
def down(*bs):
    focus()
    for b in bs: sh("xdotool", "keydown", KEY[b])
def up(*bs):
    for b in bs: sh("xdotool", "keyup", KEY[b])

DIAL_X, DIAL_Y, DIAL_R = 748, 712, 67
ang = [0.0]
def dial(deg):
    r = math.radians(deg); return int(DIAL_X + DIAL_R * math.sin(r)), int(DIAL_Y - DIAL_R * math.cos(r))
def crank(deg, dps=360.0):
    """drag the Simulator's crank dial by deg degrees at about dps degrees/second"""
    x, y = dial(ang[0]); sh("xdotool", "mousemove", x, y, "mousedown", "1")
    n = max(1, int(abs(deg) / 6)); dt = abs(deg) / dps / n
    for i in range(1, n + 1):
        x, y = dial(ang[0] + deg * i / n); sh("xdotool", "mousemove", x, y); time.sleep(dt)
    sh("xdotool", "mouseup", "1"); ang[0] = (ang[0] + deg) % 360
def rock(times=8, deg=20):
    for i in range(times): crank(deg if i % 2 == 0 else -deg, 600)
def dock_toggle(): click(658, 609)
def menu_view(rights):
    """system menu (Escape in the Simulator) -> view row (one above volume) -> Right n times -> close"""
    focus(); sh("xdotool", "key", "Escape"); time.sleep(1.0)
    tap("U", 0.3)
    for _ in range(rights): tap("R", 0.3)
    shot("menu_view_%d" % rights)
    tap("B", 1.0)
def dismiss_dialogs():
    for name in ("Playdate Developer eList", "Heads up!"):
        r = subprocess.run(["xdotool", "search", "--name", "^%s$" % name], capture_output=True, text=True)
        for w in r.stdout.split():
            sh("xdotool", "windowactivate", "--sync", w); sh("xdotool", "key", "--window", w, "Escape")

def launch():
    p = subprocess.Popen([os.path.join(SDK, "bin", "PlaydateSimulator"), PDX],
                         stdout=open(os.path.join(OUT, "sim.log"), "a"), stderr=subprocess.STDOUT)
    time.sleep(7)
    dismiss_dialogs(); time.sleep(0.5)
    sh("xdotool", "mousemove", 853, 317, "mousedown", "1", "mousemove", 853, 280,
       "mousemove", 853, 240, "mouseup", "1")       # volume up (starts silent)
    return p
def quit_sim(p):
    r = subprocess.run(["xdotool", "search", "--name", "^Playdate Simulator$"], capture_output=True, text=True)
    for w in r.stdout.split(): sh("xdotool", "windowfocus", w); sh("xdotool", "key", "ctrl+q")
    for _ in range(40):
        if p.poll() is not None: return True
        time.sleep(0.25)
    p.terminate(); return False

rec = arec = None
if VIDEO:
    # picture and sound in separate processes (one ffmpeg reading both lets the
    # sound input hold up frame grabs), losslessly and cheaply now, compressed after
    arec = subprocess.Popen(["parec", "-d", "rec.monitor", "--format=s16le", "--rate=44100", "--channels=2",
                             "--latency-msec=20", os.path.join(OUT, "raw.pcm")])
    rec = subprocess.Popen(["ffmpeg", "-y", "-loglevel", "error", "-f", "x11grab", "-framerate", "30",
                            "-video_size", "482x706", "-i", ":99+399,97",
                            "-c:v", "libx264", "-preset", "ultrafast", "-qp", "0",
                            os.path.join(OUT, "raw.mkv")], stdin=subprocess.PIPE)

sim = launch(); log("launch")
shot("01_boot"); time.sleep(2.5); shot("02_title")
tap("A", 0.8); shot("03_intro")
for _ in range(3): tap("A", 0.6)
shot("03b_play_empty")
dock_toggle(); time.sleep(0.6); log("undock")
crank(360, 300); shot("04a_crank_cw")
crank(-270, 300)
down("A"); crank(300, 360); up("A")
down("B"); crank(-240, 300); up("B")
down("A", "B"); crank(300, 400); up("A", "B")
log("stop: spin-down"); time.sleep(0.4); shot("04b_spindown"); time.sleep(3)
down("B"); rock(10); up("B"); log("rock"); shot("04c_rock"); time.sleep(1)
hold("D"); log("arm")
crank(360, 300); down("A"); crank(300, 300); up("A"); crank(-200, 400)
hold("D"); log("ring 1 closed")
hold("D"); down("B"); crank(400, 300); up("B"); down("A", "B"); crank(-300, 300); up("A", "B")
hold("D"); log("ring 2 closed"); time.sleep(1); shot("04_play")
tap("R"); crank(360, 400); log("push ring 1"); crank(-180, 300); log("brake ring 1")
hold("U"); down("A"); crank(300, 300); up("A"); hold("U"); log("overdub")
tap("L"); tap("L"); tap("L")
down("B"); hold("D", 0.8, 0); up("B"); time.sleep(0.6); log("TANK")
tap("D"); tap("A"); crank(120, 300)
for _ in range(5): tap("D", 0.15)
tap("A"); crank(120, 300); log("RAIN on"); shot("05_tank"); tap("B", 0.6)
menu_view(2); log("SYNTH"); tap("D"); tap("D"); crank(80, 300); shot("11_synth"); tap("B", 0.6)
menu_view(3); log("MIXER")
for _ in range(11): tap("D", 0.15)
crank(60, 300); shot("12_mixer"); tap("B", 0.6)
menu_view(4); log("ALBUM via menu")
shot("06_album")
for _ in range(5): tap("D", 0.3)
tap("A", 2.0); shot("10_scene_undertow"); dock_toggle(); log("dock: album mode"); time.sleep(4)
menu_view(5); log("SLOTS")
tap("A", 1.0); tap("D"); shot("07_slots"); tap("U"); tap("A", 0.6); shot("07b_slot_ask")
tap("A", 2.0); log("slot loaded")
menu_view(6); log("SETTINGS")
tap("D"); tap("D"); shot("08_settings")
for _ in range(3): tap("D")
tap("A", 0.8); shot("09_about"); tap("R"); tap("B")
log("quit"); ok = quit_sim(sim); log("quit clean: %s" % ok)
time.sleep(2)
sim = launch(); log("relaunch"); time.sleep(2.5); shot("11_title_resume")
tap("A", 2.0); shot("12_resumed"); time.sleep(4)
quit_sim(sim)
if rec:
    rec.stdin.write(b"q"); rec.stdin.flush(); rec.wait(60)
    arec.terminate(); arec.wait(10)
    sh("ffmpeg", "-y", "-loglevel", "error", "-i", os.path.join(OUT, "raw.mkv"),
       "-f", "s16le", "-ar", "44100", "-ac", "2", "-i", os.path.join(OUT, "raw.pcm"),
       "-map", "0:v", "-map", "1:a", "-shortest", "-c:v", "libx264", "-preset", "slow", "-crf", "18",
       "-pix_fmt", "yuv420p", "-c:a", "aac", "-b:a", "192k", os.path.join(OUT, "orrery_sim.mp4"))
    os.remove(os.path.join(OUT, "raw.mkv")); os.remove(os.path.join(OUT, "raw.pcm"))
log("done")
