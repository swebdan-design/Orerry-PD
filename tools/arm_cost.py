#!/usr/bin/env python3
"""
ORRERY -- by Synth Centric
CPU cost of the audio engine on the Playdate, estimated without hardware
(the method of ETCH CRANK's tools/arm_cost.py).  tests/arm/cost.c and the
engine are compiled with the SDK's device flags for the Cortex-M7 and run
under qemu-arm with instruction tracing; two run lengths are subtracted so
boot and warm-up drop out, leaving steady state per second of audio.

Instructions are exact; cycles are not.  The Playdate runs from SDRAM through
small caches, so cycles per instruction (CPI) is given as a range; the
on-device meter is the real figure.

    python3 tools/arm_cost.py [seconds]
"""
import os, re, subprocess, sys
from collections import defaultdict

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "build", "arm")
CC = os.environ.get("ARM_CC", "arm-none-eabi-gcc")
FLAGS = ("-mthumb -mcpu=cortex-m7 -mfloat-abi=hard -mfpu=fpv5-sp-d16 -D__FPU_USED=1 -O2 "
         "-falign-functions=16 -fomit-frame-pointer -mword-relocations -fno-common "
         "-ffunction-sections -fdata-sections -DTARGET_PLAYDATE=1 -DTARGET_EXTENSION=1").split()
SRC = ["src/music.c", "src/dsp.c", "src/drums.c", "src/harmony.c", "src/scenes.c",
       "corrosion/corrosion.c", "corrosion/pattern.c", "corrosion/names.c",
       "tests/arm/cost.c", "tests/arm/linux_shim.c"]

def build():
    os.makedirs(OUT, exist_ok=True)
    exe = os.path.join(OUT, "cost")
    subprocess.run([CC] + FLAGS + ["-Isrc", "-Icorrosion", "-w", "-nostartfiles", "-specs=nosys.specs",
                    "-o", exe] + [os.path.join(ROOT, s) for s in SRC] + ["-lm"], check=True, cwd=ROOT)
    return exe

def thumb_count(hexstr):
    b = bytes.fromhex(hexstr); i = n = 0
    while i + 1 < len(b):
        hw = b[i] | (b[i + 1] << 8)
        i += 4 if (hw >> 11) in (0b11101, 0b11110, 0b11111) else 2
        n += 1
    return n

def trace(exe, scen, secs):
    p = subprocess.Popen(["qemu-arm", "-cpu", "max", "-d", "in_asm,exec,nochain", exe, scen, str(secs)],
                         stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True, bufsize=1 << 20)
    tb = {}; per = defaultdict(int); in_pc = None; hexbuf = ""
    for line in p.stderr:
        if line.startswith("Trace"):
            pc = int(line[line.index("[") + 1:].split("/")[1], 16)
            per[line[line.index("]") + 1:].strip()] += tb.get(pc, 1)
        elif line.startswith("IN:"):
            in_pc, hexbuf = None, ""
        elif line.startswith("0x") and in_pc is None:
            in_pc = int(line.split(":")[0], 16)
        elif line.startswith("OBJD-T:"):
            hexbuf += line[7:].strip()
        elif line.strip() == "" and in_pc is not None and hexbuf:
            tb[in_pc] = thumb_count(hexbuf); in_pc, hexbuf = None, ""
    p.wait()
    return per

def main():
    secs = float(sys.argv[1]) if len(sys.argv) > 1 else 1.0
    exe = build()
    print("ORRERY audio engine, Cortex-M7 build under qemu (%.1f s steady state)" % secs)
    print("M instructions per second of audio; % of a 168 MHz core at CPI 1.0 / 1.5 / 2.5\n")
    for scen in ("idle", "two", "full"):
        a = trace(exe, scen, 0.0); b = trace(exe, scen, secs)
        d = {k: (b.get(k, 0) - a.get(k, 0)) / secs for k in set(a) | set(b)}
        tot = sum(v for v in d.values() if v > 0)
        print("%-5s %7.2f M/s   %5.1f%% / %5.1f%% / %5.1f%%" % (scen, tot / 1e6, tot / 168e6 * 100,
              tot * 1.5 / 168e6 * 100, tot * 2.5 / 168e6 * 100))
        top = sorted(d.items(), key=lambda kv: -kv[1])[:6]
        print("      " + ", ".join("%s %.1f" % (k.split(".")[0] or "?", v / 1e6) for k, v in top if v > 0))

if __name__ == "__main__":
    main()
