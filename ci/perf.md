### Frame timing (PyBoy, 3600 frames of scripted play per mode)

| Mode | Loop frames | Lag frames (stutter) | Latest finish scanline | Frames ending in VBlank |
|---|---|---|---|---|
| DMG | 3758 | 0 | 140 / 143 | 0 |
| CGB | 3757 | 0 | 140 / 143 | 0 |

Result: **no lag frames**

#### DMG cost per main-loop iteration (scanlines, budget 154)

| Mode | Work in that frame | Count | Avg | Max | Over budget |
|---|---|---|---|---|---|
| RUNNING | HUDPREP+ROWWRITE | 14 | 106.1 | 147 | 0 |
| RUNNING | ROWBUILD+ROWWRITE | 64 | 124.4 | 137 | 0 |
| RUNNING | NEWBLK | 16 | 124.6 | 133 | 0 |
| RUNNING | ROWBUILD | 17 | 120.9 | 133 | 0 |
| RUNNING | HUDFLUSH | 27 | 96.9 | 125 | 0 |
| RUNNING | ROWWRITE | 15 | 103.7 | 117 | 0 |
| RUNNING | NEWBLK+HUDFLUSH | 1 | 117.0 | 117 | 0 |
| SCROLL_IN | HUDPREP | 15 | 103.3 | 112 | 0 |
| RUNNING | plain | 345 | 96.0 | 111 | 0 |
| RUNNING | HUDPREP | 14 | 106.1 | 109 | 0 |
| SCROLL_IN | ROWBUILD+ROWWRITE | 150 | 72.9 | 84 | 0 |
| INTRO | ROWBUILD+ROWWRITE | 17 | 83.4 | 84 | 0 |
| EXPLODING | ROWWRITE | 1 | 81.0 | 81 | 0 |
| EXPLODING | plain | 1343 | 46.5 | 77 | 0 |
| SCROLL_IN | NEWBLK | 60 | 67.5 | 76 | 0 |
| SCROLL_IN | ROWBUILD | 60 | 65.1 | 75 | 0 |
| GAME_OVER | HUDPREP | 3 | 56.3 | 58 | 0 |
| INTRO | ROWWRITE | 2 | 55.5 | 56 | 0 |
| SCROLL_IN | HUDFLUSH | 14 | 55.0 | 55 | 0 |
| SCROLL_IN | ROWWRITE | 45 | 48.0 | 54 | 0 |
| GAME_OVER | HUDFLUSH | 3 | 49.3 | 51 | 0 |
| SCROLL_IN | plain | 827 | 36.5 | 49 | 0 |
| GAME_OVER | plain | 630 | 46.4 | 49 | 0 |
| INTRO | plain | 62 | 46.8 | 47 | 0 |

Worst iterations: 147@t2718(RUNNING,HUDPREP+ROWWRITE,spr=16), 142@t372(RUNNING,HUDPREP+ROWWRITE,spr=13), 141@t1257(RUNNING,HUDPREP+ROWWRITE,spr=11), 137@t2700(RUNNING,ROWBUILD+ROWWRITE,spr=18), 136@t2701(RUNNING,ROWBUILD+ROWWRITE,spr=18), 135@t371(RUNNING,ROWBUILD+ROWWRITE,spr=13), 135@t387(RUNNING,ROWBUILD+ROWWRITE,spr=14), 134@t2634(RUNNING,ROWBUILD+ROWWRITE,spr=15)

#### CGB cost per main-loop iteration (scanlines, budget 154)

| Mode | Work in that frame | Count | Avg | Max | Over budget |
|---|---|---|---|---|---|
| RUNNING | HUDPREP+ROWWRITE | 14 | 106.1 | 147 | 0 |
| RUNNING | ROWBUILD+ROWWRITE | 64 | 124.3 | 137 | 0 |
| RUNNING | NEWBLK | 17 | 123.9 | 133 | 0 |
| RUNNING | ROWBUILD | 17 | 121.0 | 133 | 0 |
| RUNNING | HUDFLUSH | 28 | 98.0 | 125 | 0 |
| RUNNING | ROWWRITE | 15 | 104.1 | 117 | 0 |
| SCROLL_IN | HUDPREP | 15 | 103.3 | 112 | 0 |
| RUNNING | plain | 344 | 96.1 | 111 | 0 |
| RUNNING | HUDPREP | 14 | 106.3 | 109 | 0 |
| SCROLL_IN | ROWBUILD+ROWWRITE | 150 | 73.4 | 84 | 0 |
| INTRO | ROWBUILD+ROWWRITE | 17 | 83.4 | 84 | 0 |
| EXPLODING | ROWWRITE | 1 | 81.0 | 81 | 0 |
| EXPLODING | plain | 1343 | 46.5 | 77 | 0 |
| SCROLL_IN | NEWBLK | 60 | 67.5 | 76 | 0 |
| SCROLL_IN | ROWBUILD | 60 | 65.1 | 75 | 0 |
| SCROLL_IN | ROWWRITE | 45 | 48.5 | 60 | 0 |
| GAME_OVER | HUDPREP | 3 | 56.3 | 58 | 0 |
| INTRO | ROWWRITE | 2 | 55.5 | 56 | 0 |
| SCROLL_IN | HUDFLUSH | 14 | 55.0 | 55 | 0 |
| GAME_OVER | HUDFLUSH | 3 | 49.3 | 51 | 0 |
| SCROLL_IN | plain | 827 | 36.5 | 49 | 0 |
| GAME_OVER | plain | 630 | 46.4 | 49 | 0 |
| INTRO | plain | 61 | 46.8 | 47 | 0 |

Worst iterations: 147@t2718(RUNNING,HUDPREP+ROWWRITE,spr=16), 142@t372(RUNNING,HUDPREP+ROWWRITE,spr=13), 141@t1257(RUNNING,HUDPREP+ROWWRITE,spr=11), 137@t2700(RUNNING,ROWBUILD+ROWWRITE,spr=18), 136@t2701(RUNNING,ROWBUILD+ROWWRITE,spr=18), 135@t371(RUNNING,ROWBUILD+ROWWRITE,spr=13), 135@t387(RUNNING,ROWBUILD+ROWWRITE,spr=14), 134@t2634(RUNNING,ROWBUILD+ROWWRITE,spr=15)
