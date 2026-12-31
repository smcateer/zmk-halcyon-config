"""Summarise Linux evtest output without storing key identities or coordinates."""
import math
import re
import sys

frames = []
motion = False
keys = 0
for line in sys.stdin:
    if "(EV_REL)" in line and ("(REL_X)" in line or "(REL_Y)" in line):
        motion = True
    if "(EV_KEY)" in line and "value 1" in line:
        keys += 1
    if "SYN_REPORT" in line:
        match = re.search(r"time (\d+\.\d+)", line)
        if match and motion:
            frames.append(float(match[1]))
        motion = False
if len(frames) < 2 or frames[-1] <= frames[0]:
    sys.exit("Need two or more timed movement reports. Check the pointer event device.")
gaps = sorted((b-a)*1000 for a,b in zip(frames,frames[1:]))
print(f"{len(frames)} movement frames, {keys} button/key presses on this interface")
print(f"{len(gaps)/(frames[-1]-frames[0]):.1f} frames/s")
for p in (50,95,99,100):
    print(f"p{p} gap {gaps[math.ceil(p*len(gaps)/100)-1]:.3f} ms")
