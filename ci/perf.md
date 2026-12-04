### Frame timing (PyBoy, 3600 frames of scripted play per mode)

| Mode | Loop frames | Lag frames (stutter) | Latest finish scanline | Frames ending in VBlank |
|---|---|---|---|---|
| DMG | 3758 | 0 | 137 / 143 | 0 |
| CGB | 3757 | 1 | 139 / 143 | 1 |

Result: **1 lag frame(s) detected**

#### DMG cost per main-loop iteration (scanlines, budget 154)

| Mode | Work in that frame | Count | Avg | Max | Over budget |
|---|---|---|---|---|---|
| RUNNING | HUDPREP+ROWWRITE | 14 | 105.0 | 144 | 0 |
| RUNNING | ROWBUILD+ROWWRITE | 64 | 123.1 | 134 | 0 |
| RUNNING | NEWBLK | 16 | 122.6 | 130 | 0 |
| RUNNING | ROWBUILD | 17 | 119.1 | 130 | 0 |
| RUNNING | HUDFLUSH | 27 | 95.2 | 122 | 0 |
| RUNNING | NEWBLK+HUDFLUSH | 1 | 115.0 | 115 | 0 |
| RUNNING | ROWWRITE | 15 | 102.1 | 114 | 0 |
| SCROLL_IN | HUDPREP | 15 | 103.1 | 112 | 0 |
| RUNNING | plain | 345 | 94.4 | 108 | 0 |
| RUNNING | HUDPREP | 14 | 104.4 | 107 | 0 |
| SCROLL_IN | ROWBUILD+ROWWRITE | 150 | 72.2 | 83 | 0 |
| INTRO | ROWBUILD+ROWWRITE | 17 | 82.4 | 83 | 0 |
| EXPLODING | ROWWRITE | 1 | 79.0 | 79 | 0 |
| SCROLL_IN | NEWBLK | 60 | 66.7 | 75 | 0 |
| EXPLODING | plain | 1343 | 44.9 | 75 | 0 |
| SCROLL_IN | ROWBUILD | 60 | 64.2 | 74 | 0 |
| GAME_OVER | HUDPREP | 3 | 54.3 | 56 | 0 |
| SCROLL_IN | HUDFLUSH | 14 | 55.0 | 55 | 0 |
| INTRO | ROWWRITE | 2 | 54.0 | 54 | 0 |
| SCROLL_IN | ROWWRITE | 45 | 47.3 | 53 | 0 |
| GAME_OVER | HUDFLUSH | 3 | 47.7 | 49 | 0 |
| SCROLL_IN | plain | 827 | 35.5 | 48 | 0 |
| GAME_OVER | plain | 630 | 44.5 | 48 | 0 |
| INTRO | plain | 62 | 45.2 | 46 | 0 |

Worst iterations: 144@t2718(RUNNING,HUDPREP+ROWWRITE,spr=16), 141@t372(RUNNING,HUDPREP+ROWWRITE,spr=13), 140@t1257(RUNNING,HUDPREP+ROWWRITE,spr=11), 134@t371(RUNNING,ROWBUILD+ROWWRITE,spr=13), 134@t387(RUNNING,ROWBUILD+ROWWRITE,spr=14), 134@t2700(RUNNING,ROWBUILD+ROWWRITE,spr=18), 133@t2654(RUNNING,HUDPREP+ROWWRITE,spr=12), 133@t2701(RUNNING,ROWBUILD+ROWWRITE,spr=18)

#### CGB cost per main-loop iteration (scanlines, budget 154)

| Mode | Work in that frame | Count | Avg | Max | Over budget |
|---|---|---|---|---|---|
| RUNNING | ROWBUILD+ROWWRITE | 80 | 126.5 | 156 | 1 |
| RUNNING | HUDPREP+ROWWRITE | 13 | 107.2 | 146 | 0 |
| RUNNING | NEWBLK | 22 | 120.2 | 130 | 0 |
| RUNNING | ROWBUILD | 23 | 117.2 | 129 | 0 |
| RUNNING | HUDPREP | 19 | 105.3 | 124 | 0 |
| RUNNING | HUDFLUSH | 31 | 97.1 | 123 | 0 |
| RUNNING | ROWWRITE | 21 | 104.4 | 118 | 0 |
| SCROLL_IN | HUDPREP | 12 | 103.1 | 114 | 0 |
| RUNNING | NEWBLK+HUDFLUSH | 1 | 113.0 | 113 | 0 |
| RUNNING | plain | 540 | 93.3 | 110 | 0 |
| SCROLL_IN | ROWBUILD+ROWWRITE | 130 | 73.0 | 84 | 0 |
| INTRO | ROWBUILD+ROWWRITE | 15 | 83.3 | 84 | 0 |
| EXPLODING | plain | 1152 | 45.6 | 82 | 0 |
| SCROLL_IN | NEWBLK | 52 | 66.7 | 75 | 0 |
| SCROLL_IN | ROWBUILD | 52 | 64.3 | 74 | 0 |
| GAME_OVER | HUDPREP | 3 | 53.7 | 65 | 0 |
| SCROLL_IN | ROWWRITE | 39 | 48.2 | 59 | 0 |
| GAME_OVER | HUDFLUSH | 3 | 47.7 | 59 | 0 |
| GAME_OVER | plain | 748 | 44.4 | 57 | 0 |
| INTRO | ROWWRITE | 2 | 54.5 | 55 | 0 |
| SCROLL_IN | HUDFLUSH | 12 | 55.0 | 55 | 0 |
| SCROLL_IN | plain | 717 | 35.5 | 48 | 0 |
| INTRO | plain | 59 | 45.2 | 46 | 0 |

Worst iterations: 156@t2306(RUNNING,ROWBUILD+ROWWRITE,spr=16), 146@t387(RUNNING,ROWBUILD+ROWWRITE,spr=14), 146@t2358(RUNNING,HUDPREP+ROWWRITE,spr=18), 144@t385(RUNNING,ROWBUILD+ROWWRITE,spr=17), 142@t372(RUNNING,HUDPREP+ROWWRITE,spr=13), 140@t2293(RUNNING,HUDPREP+ROWWRITE,spr=12), 140@t2308(RUNNING,ROWBUILD+ROWWRITE,spr=13), 138@t2309(RUNNING,ROWBUILD+ROWWRITE,spr=13)
