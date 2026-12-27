import sys, subprocess, numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter
T = sys.argv[1]; W, H = int(sys.argv[2]), int(sys.argv[3]); out = sys.argv[4]
FPS = 30
raw = np.fromfile(f'{T}/trailer.gray', np.uint8).reshape(-1, 240, 400)
shots = {}
for l in open(f'{T}/shots.txt'):
    _, n, f = l.split(); shots[n] = int(f)
DARK = np.array([24, 22, 19], np.float32); LIGHT = np.array([226, 219, 200], np.float32)
BG = np.array([10, 9, 8], np.float32)
FONT = '/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'
FONTB = '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
portrait = H > W

# timeline: (seconds, kind, shot, offset_s, text, sub). Every segment is
# footage with its own sound; a 'card' is the same footage darkened under a title
TL = [
 (3.0, 'card', 'title', 0.0, 'SYNTH CENTRIC', 'PRESENTS'),
 (2.2, 'shot', 'title', 3.0, None, None),
 (2.6, 'card', 'live', 0.0, 'MUSIC YOU KEEP ALIVE', 'BY TURNING IT'),
 (5.2, 'shot', 'live', 2.6, 'THE CRANK IS THE INSTRUMENT', None),
 (1.8, 'card', 'record', 0.0, 'RECORD A PHRASE', None),
 (4.0, 'shot', 'record', 1.8, None, None),
 (2.0, 'card', 'ring1', 0.3, 'IT KEEPS SPINNING', None),
 (3.5, 'shot', 'ring1', 2.3, None, None),
 (5.0, 'shot', 'tworings', 0.4, 'TWO RINGS. SLOWING. BREATHING.', None),
 (3.6, 'shot', 'push', 0.0, 'PUSH THEM BACK TO LIFE', None),
 (2.2, 'card', 'tank', 0.0, 'NINE GENERATORS', 'LISTEN AND ANSWER'),
 (2.5, 'shot', 'tank', 2.2, None, None),
 (4.2, 'shot', 'rain', 1.0, 'RAIN', None),
 (4.8, 'shot', 'silt', 1.6, 'A LITTLE MUSIC POND', None),
 (4.5, 'shot', 'drums', 0.6, 'AN 808 IN THE TANK', None),
 (2.7, 'shot', 'synth', 0.2, 'SHAPE EVERY SOUND', None),
 (2.8, 'shot', 'mixer', 0.3, None, None),
 (3.1, 'shot', 'album', 0.3, 'NINE SCENES', 'AN ALBUM THAT PLAYS ITSELF'),
 (6.0, 'shot', 'albumplay', 1.0, 'NEVER THE SAME TWICE', None),
 (8.0, 'end', 'albumplay', 7.0, 'ORRERY', 'BY SYNTH CENTRIC'),
]
total = sum(t[0] for t in TL)
XF = 10  # crossfade frames

def font(sz, bold=False): return ImageFont.truetype(FONTB if bold else FONT, sz)
def spaced(draw, cx, y, text, f, fill, track, maxw=None):
    maxw = maxw or W * 0.88
    while True:
        ws = [draw.textlength(c, font=f) for c in text]
        tw = sum(ws) + track * (len(text) - 1)
        if tw <= maxw or f.size < 10: break
        k = maxw / tw; f = font(max(9, int(f.size * k)), f.path.endswith('Bold.ttf')); track *= k
    ws = [draw.textlength(c, font=f) for c in text]
    tw = sum(ws) + track * (len(text) - 1); x = cx - tw / 2
    for c, w in zip(text, ws):
        draw.text((x, y), c, font=f, fill=fill); x += w + track
# vignette and grain
yy, xx = np.mgrid[0:H, 0:W]
r = np.sqrt(((xx - W / 2) / (W / 2)) ** 2 + ((yy - H / 2) / (H / 2)) ** 2)
VIG = np.clip(1.15 - 0.45 * r ** 2, 0.35, 1.0)[..., None].astype(np.float32)
rng = np.random.default_rng(3)
GRAIN = [rng.normal(0, 2.2, (H, W, 1)).astype(np.float32) for _ in range(3)]

base_scale = (W * 0.78) / 400 if not portrait else (W * 1.0) / 400
def screen(frame_idx, t01, kind_zoom=1.0):
    g = raw[min(frame_idx, len(raw) - 1)].astype(np.float32)[..., None] / 255.0
    rgb = DARK + (LIGHT - DARK) * g
    im = Image.fromarray(rgb.astype(np.uint8))
    s = base_scale * kind_zoom * (1.0 + 0.05 * t01)           # the slow push-in
    sw, sh = int(400 * s), int(240 * s)
    im = im.resize((sw, sh), Image.NEAREST)
    canvas = Image.new('RGB', (W, H), tuple(BG.astype(int)))
    cy = int(H * 0.455) if not portrait else int(H * 0.47)
    canvas.paste(im, ((W - sw) // 2, cy - sh // 2))
    # soft glow of the lit pixels
    glow = canvas.resize((W // 8, H // 8), Image.BILINEAR).filter(ImageFilter.GaussianBlur(3)).resize((W, H), Image.BILINEAR)
    a = np.asarray(canvas, np.float32) + 0.55 * np.asarray(glow, np.float32)
    return a, (cy, sh)

def caption(a, text, sub, alpha, geom):
    if not text or alpha <= 0: return a
    im = Image.new('RGB', (W, H)); d = ImageDraw.Draw(im)
    cy, sh = geom
    sz = int(W * (0.032 if not portrait else 0.055))
    y = (H - int(H * 0.055)) if not portrait else cy + sh // 2 + int(H * 0.07)
    if not portrait:  # darken the bottom for legibility
        a = a * np.clip(1 - 0.6 * alpha * np.clip((yy[..., None] - H * 0.78) / (H * 0.22), 0, 1), 0, 1)
    spaced(d, W / 2, y - sz, text, font(sz, True), (255, 255, 255), sz * 0.28)
    if sub: spaced(d, W / 2, y + sz * 0.5, sub, font(int(sz * 0.55)), (200, 200, 200), sz * 0.2)
    m = np.asarray(im, np.float32) / 255.0
    col = LIGHT[None, None, :]
    return a * (1 - m * alpha) + col * m * alpha * 1.05

def card(text, sub, t01, big=False, under=None):
    im = Image.new('RGB', (W, H), (0, 0, 0)); d = ImageDraw.Draw(im)
    unit = W if not portrait else W * 1.5
    sz = int(unit * (0.05 if not big else 0.11))
    grow = 1 + 0.03 * t01
    sz = int(sz * grow)
    spaced(d, W / 2, H / 2 - sz * (0.9 if sub else 0.55), text, font(sz, True), tuple(LIGHT.astype(int)), sz * (0.35 if big else 0.3))
    if sub: spaced(d, W / 2, H / 2 + sz * (0.35 if not big else 0.45), sub, font(int(sz * (0.42 if not big else 0.3))), (170, 165, 150), sz * 0.18)
    m0 = np.asarray(im, np.float32) / 255.0
    a = (under * (0.10 if big else 0.22)) * (1 - m0) + m0 * 255.0
    if big:  # the end card: an orbit drawn under the name
        o = Image.new('L', (W, H)); od = ImageDraw.Draw(o)
        R = int(min(W, H) * 0.32); cx, cy = W // 2, H // 2 - int(sz * 0.2)
        od.ellipse((cx - R, cy - R, cx + R, cy + R), outline=60, width=max(2, W // 640))
        import math
        ang = t01 * 2.2 + 0.6; px, py = cx + R * math.sin(ang), cy - R * math.cos(ang)
        od.ellipse((px - W // 160, py - W // 160, px + W // 160, py + W // 160), fill=230)
        o = o.filter(ImageFilter.GaussianBlur(1))
        m = np.asarray(o, np.float32)[..., None] / 255.0
        a = a * (1 - m) + LIGHT * m
        f2 = font(int(unit * 0.018)); d2 = ImageDraw.Draw(im := Image.new('RGB', (W, H)))
        spaced(d2, W / 2, H * (0.86 if not portrait else 0.8), 'FOR PLAYDATE', f2, (255, 255, 255), unit * 0.008)
        mm = np.asarray(im, np.float32) / 255.0
        a = a * (1 - mm) + np.array([140, 135, 122], np.float32) * mm
    return a

def render(seg, k, n):
    dur, kind, shot, off, text, sub = seg
    t01 = min(1.0, k / max(1, n - 1))
    a, geom = screen(shots[shot] + int(off * FPS) + k, t01)
    if kind == 'shot':
        ca = min(1, k / 12, (n - k) / 12) if text else 0
        a = caption(a, text, sub, ca, geom)
        if portrait:
            im = Image.new('RGB', (W, H)); d = ImageDraw.Draw(im)
            spaced(d, W / 2, geom[0] - geom[1] // 2 - int(H * 0.09), 'ORRERY', font(int(W * 0.06), True), (255, 255, 255), W * 0.03)
            m = np.asarray(im, np.float32) / 255.0 * 0.55
            a = a * (1 - m) + LIGHT * m
        return a
    return card(text, sub, t01, big=(kind == 'end'), under=a)

import wave
wv = wave.open(f'{T}/trailer.wav'); SR = wv.getframerate()
snd = np.frombuffer(wv.readframes(wv.getnframes()), np.int16).reshape(-1, 2).astype(np.float32)
SPF = SR // FPS
def clip(f0, nf):
    s0 = f0 * SPF; return snd[s0:s0 + nf * SPF]
NT = sum(int(t[0] * FPS) for t in TL)
mix = np.zeros((NT * SPF, 2), np.float32)
pos = 0
for si, seg in enumerate(TL):
    n = int(seg[0] * FPS); f0 = shots[seg[2]] + int(seg[3] * FPS)
    c = clip(f0, n + XF).copy()                          # runs on under the next segment's crossfade
    L = XF * SPF
    if si > 0: c[:L] *= np.sin(np.linspace(0, np.pi / 2, L))[:, None]
    if si < len(TL) - 1: c[n * SPF:] *= np.cos(np.linspace(0, np.pi / 2, len(c) - n * SPF))[:, None]
    else: c = c[:n * SPF]
    e = min(len(mix), pos * SPF + len(c)); mix[pos * SPF:e] += c[:e - pos * SPF]
    pos += n
# fade in, and out over the end card
fi_n = SR * 1; mix[:fi_n] *= np.linspace(0, 1, fi_n)[:, None]
fo = int(SR * 4.5); mix[-fo:] *= np.linspace(1, 0, fo)[:, None] ** 1.5
pk = np.abs(mix).max(); mix *= (0.89 * 32767 / pk) if pk > 0 else 1
wo = wave.open(f'{T}/cut.wav', 'wb'); wo.setnchannels(2); wo.setsampwidth(2); wo.setframerate(SR)
wo.writeframes(mix.astype(np.int16).tobytes()); wo.close()
ff = subprocess.Popen(['ffmpeg', '-v', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{W}x{H}', '-r', str(FPS), '-i', '-',
                       '-i', f'{T}/cut.wav',
                       '-c:v', 'libx264', '-preset', 'medium', '-crf', '20', '-tune', 'film', '-pix_fmt', 'yuv420p', '-c:a', 'aac', '-b:a', '256k',
                       '-shortest', '-movflags', '+faststart', out], stdin=subprocess.PIPE)
fi = 0
for si, seg in enumerate(TL):
    n = int(seg[0] * FPS)
    for k in range(n):
        a = render(seg, k, n)
        if si > 0 and k < XF:                                # the last segment's footage keeps moving under the fade
            ps = TL[si - 1]; pn = int(ps[0] * FPS)
            w = (k + 1) / (XF + 1); a = render(ps, pn + k, pn) * (1 - w) + a * w
        fade = min(1, fi / 30, (NT - fi) / 45)
        a = (a * VIG + GRAIN[(fi // 3) % 3]) * fade
        ff.stdin.write(np.clip(a, 0, 255).astype(np.uint8).tobytes())
        fi += 1
ff.stdin.close(); ff.wait()
print(out, fi, 'frames', NT / FPS, 's')
