#!/usr/bin/env python3
"""Headless frame-timing profiler for river_raid.gb (runs in CI with PyBoy).

Reads the perf_* counters that src/main.c keeps in WRAM:
  perf_frames       main-loop iterations
  perf_lag_frames   VBlanks missed because a frame took longer than 1/60 s
  perf_ly_max       latest scanline (0..143) at which the CPU work finished
  perf_late_frames  frames whose CPU work ended inside VBlank
  perf_cost/ctx/... per-iteration cost in scanlines and what work ran

A lag frame is exactly the "small stutter" a player sees, so the goal is
perf_lag_frames == 0 in every scenario.

Usage: profile_rom.py ROM NOI OUTDIR [--max-lag N]
"""
import argparse
import os
import re
import sys

from pyboy import PyBoy

SYMBOLS = ["_perf_frames", "_perf_lag_frames", "_perf_ly_max", "_perf_late_frames",
           "_perf_cost", "_perf_ctx", "_perf_mode", "_perf_spr"]

BUDGET = 154  # scanlines per frame
CTX_BITS = [(0x01, "NEWBLK"), (0x02, "ROWBUILD"), (0x04, "HUDPREP"), (0x08, "REDRAW"),
            (0x10, "ROWWRITE"), (0x20, "HUDFLUSH"), (0x40, "BRIDGE")]


def ctx_name(c):
    names = [n for b, n in CTX_BITS if c & b]
    return "+".join(names) if names else "plain"


def mode_name(m):
    if m == 0:
        return "RUNNING"
    if m == 48:
        return "INTRO"
    if 48 < m <= 127:
        return "SCROLL_IN"
    if 128 <= m <= 223:
        return "EXPLODING"
    if m == 255:
        return "GAME_OVER"
    return str(m)


def u16(pb, addr):
    return pb.memory[addr] | (pb.memory[addr + 1] << 8)


class Sampler:
    """Collects one sample per main-loop iteration (dedup by perf_frames)."""

    def __init__(self, pb, syms):
        self.pb = pb
        self.syms = syms
        self.last = None
        self.samples = []

    def poll(self, tick_no):
        m = self.pb.memory
        s = self.syms
        fr = u16(self.pb, s["_perf_frames"])
        if fr == self.last:
            return
        self.last = fr
        ctx = m[s["_perf_ctx"]]
        if ctx & 0x08:  # LCD-off redraw: not measurable, not a stutter
            return
        self.samples.append((tick_no, u16(self.pb, s["_perf_cost"]), ctx, m[s["_perf_mode"]], m[s["_perf_spr"]]))


def read_noi(path):
    syms = {}
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        for line in f:
            m = re.match(r"DEF\s+(\S+)\s+0x([0-9A-Fa-f]+)", line)
            if m:
                syms[m.group(1)] = int(m.group(2), 16)
    missing = [s for s in SYMBOLS if s not in syms]
    if missing:
        raise SystemExit("symbols not found in %s: %s" % (path, ", ".join(missing)))
    return syms


def read_perf(pb, syms):
    return {
        "frames": u16(pb, syms["_perf_frames"]),
        "lag": u16(pb, syms["_perf_lag_frames"]),
        "ly_max": pb.memory[syms["_perf_ly_max"]],
        "late": pb.memory[syms["_perf_late_frames"]],
    }


def run_scenario(rom, syms, outdir, cgb, label, play_frames):
    pb = PyBoy(rom, window="null", cgb=cgb, sound_emulated=False)
    pb.set_emulation_speed(0)
    sampler = Sampler(pb, syms)
    tick_no = [0]

    def tick(n=1, render=False):
        for _ in range(n):
            pb.tick(1, render)
            tick_no[0] += 1
            sampler.poll(tick_no[0])

    def tap(button, frames=2):
        pb.button_press(button)
        tick(frames)
        pb.button_release(button)
        tick(1)

    tick(199)
    tick(1, True)  # boot + title scroll-in
    pb.screen.image.save(os.path.join(outdir, "%s-title.png" % label))

    tap("start")
    tick(100)  # game scroll-in
    tap("a")

    held = set()

    def hold(btns):
        for b in list(held):
            if b not in btns:
                pb.button_release(b)
                held.discard(b)
        for b in btns:
            if b not in held:
                pb.button_press(b)
                held.add(b)

    for f in range(play_frames):
        phase = (f // 45) % 8
        btns = {"up"}  # max speed = heaviest streaming load
        if phase in (1, 2):
            btns.add("left")
        elif phase in (5, 6):
            btns.add("right")
        if phase == 7:
            btns = {"down"}
        if f % 8 < 2:
            btns.add("a")
        if f % 400 == 399:
            btns.add("start")  # restarts after game over, ignored while flying
        hold(btns)
        render = f in (600, 1800, play_frames - 1)
        tick(1, render)
        if render:
            pb.screen.image.save(os.path.join(outdir, "%s-play-%05d.png" % (label, f)))
    hold(set())

    perf = read_perf(pb, syms)
    pb.stop(save=False)
    return perf, sampler.samples


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("rom")
    ap.add_argument("noi")
    ap.add_argument("outdir")
    ap.add_argument("--frames", type=int, default=3600)
    ap.add_argument("--max-lag", type=int, default=-1, help="fail if lag frames exceed this (-1 = report only)")
    args = ap.parse_args()

    os.makedirs(args.outdir, exist_ok=True)
    syms = read_noi(args.noi)

    rows = []
    worst = 0
    breakdown = []
    for cgb, label in ((False, "dmg"), (True, "cgb")):
        perf, samples = run_scenario(args.rom, syms, args.outdir, cgb, label, args.frames)
        worst = max(worst, perf["lag"])
        rows.append((label.upper(), perf))
        breakdown.append((label.upper(), samples))

    lines = [
        "### Frame timing (PyBoy, %d frames of scripted play per mode)" % args.frames,
        "",
        "| Mode | Loop frames | Lag frames (stutter) | Latest finish scanline | Frames ending in VBlank |",
        "|---|---|---|---|---|",
    ]
    for label, p in rows:
        lines.append("| %s | %d | %d | %d / 143 | %d |" % (label, p["frames"], p["lag"], p["ly_max"], p["late"]))
    lines.append("")
    lines.append("Result: **%s**" % ("no lag frames" if worst == 0 else "%d lag frame(s) detected" % worst))

    for label, samples in breakdown:
        groups = {}
        for (_, cost, ctx, mode, spr) in samples:
            key = (mode_name(mode), ctx_name(ctx & 0x77))
            g = groups.setdefault(key, [0, 0, 0, 0])
            g[0] += 1
            g[1] += cost
            g[2] = max(g[2], cost)
            if cost > BUDGET:
                g[3] += 1
        lines.append("")
        lines.append("#### %s cost per main-loop iteration (scanlines, budget %d)" % (label, BUDGET))
        lines.append("")
        lines.append("| Mode | Work in that frame | Count | Avg | Max | Over budget |")
        lines.append("|---|---|---|---|---|---|")
        for key in sorted(groups, key=lambda k: -groups[k][2]):
            g = groups[key]
            lines.append("| %s | %s | %d | %.1f | %d | %d |" % (key[0], key[1], g[0], g[1] / float(g[0]), g[2], g[3]))
        worst8 = sorted(samples, key=lambda s: -s[1])[:8]
        lines.append("")
        lines.append("Worst iterations: " + ", ".join(
            "%d@t%d(%s,%s,spr=%d)" % (c, t, mode_name(m), ctx_name(x), sp) for (t, c, x, m, sp) in worst8))
    report = "\n".join(lines)
    print(report)
    with open(os.path.join(args.outdir, "perf.md"), "w", encoding="utf-8") as f:
        f.write(report + "\n")

    if args.max_lag >= 0 and worst > args.max_lag:
        sys.exit(1)


if __name__ == "__main__":
    main()
