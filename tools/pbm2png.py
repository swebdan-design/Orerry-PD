#!/usr/bin/env python3
# ORRERY -- a Synth Centric release
# PBM frames from host/sim to PNGs.  Screens are drawn in the Playdate's
# reflective-LCD tones; launcher art is cropped and kept pure 1-bit.
#   tools/pbm2png.py DIR [--scale 2] [--launcher]
import sys, glob, os
from PIL import Image

def main():
    d = sys.argv[1]
    scale = int(sys.argv[sys.argv.index('--scale') + 1]) if '--scale' in sys.argv else 2
    launcher = '--launcher' in sys.argv
    for p in sorted(glob.glob(os.path.join(d, '*.pbm'))):
        im = Image.open(p).convert('1')
        name = os.path.splitext(os.path.basename(p))[0]
        if launcher:
            crops = {'card_full': ('card.png', (0, 0, 350, 155)),
                     'icon_full': ('icon.png', (0, 0, 32, 32)),
                     'launch_full': ('launchImage.png', (0, 0, 400, 240))}
            if name in crops:
                out, box = crops[name]
                im.crop(box).save(os.path.join(d, out))
            os.remove(p)
            continue
        # PBM 1 = black; draw dark ground and light pixels in LCD tones
        g = im.convert('L')
        rgb = Image.new('RGB', g.size)
        px, gp = rgb.load(), g.load()
        for y in range(g.size[1]):
            for x in range(g.size[0]):
                px[x, y] = (49, 47, 40) if gp[x, y] == 0 else (177, 175, 168)
        rgb = rgb.resize((g.size[0] * scale, g.size[1] * scale), Image.NEAREST)
        rgb.save(os.path.join(d, name + '.png'))
        os.remove(p)

main()
