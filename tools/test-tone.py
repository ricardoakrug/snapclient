#!/usr/bin/env python3
"""Quiet, time-limited PCM source for recovery proofs (1% full-scale, stereo)."""

import array
import math
import sys
import time

frames = 882
chunk = array.array("h")
for i in range(frames):
    sample = round(327 * math.sin(2 * math.pi * 450 * i / 44100))
    chunk.extend((sample, sample))
if sys.byteorder != "little":
    chunk.byteswap()
block = chunk.tobytes()
deadline = time.monotonic() + 600
while time.monotonic() < deadline:
    try:
        with open("/tmp/snapfifo-casa", "wb", buffering=0) as stream:
            next_write = time.monotonic()
            while time.monotonic() < deadline:
                stream.write(block)
                next_write += 0.02
                time.sleep(max(0, next_write - time.monotonic()))
    except (BrokenPipeError, FileNotFoundError):
        time.sleep(0.2)
