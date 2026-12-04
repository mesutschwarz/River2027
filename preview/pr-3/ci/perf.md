### Frame timing (PyBoy, 3600 frames of scripted play per mode)

| Mode | Loop frames | Lag frames (stutter) | Latest finish scanline | Frames ending in VBlank |
|---|---|---|---|---|
| DMG | 3758 | 0 | 132 / 143 | 0 |
| CGB | 3758 | 0 | 131 / 143 | 0 |

Result: **no lag frames**

#### DMG cost per main-loop iteration (scanlines, budget 154)

| Mode | Work in that frame | Count | Avg | Max | Over budget |
|---|---|---|---|---|---|
| RUNNING | HUDPREP | 26 | 104.3 | 139 | 0 |
| RUNNING | NEWBLK | 16 | 122.6 | 130 | 0 |
| RUNNING | ROWBUILD | 91 | 117.1 | 130 | 0 |
| RUNNING | HUDFLUSH | 25 | 97.4 | 126 | 0 |
| RUNNING | NEWBLK+HUDFLUSH | 1 | 115.0 | 115 | 0 |
| RUNNING | ROWWRITE | 104 | 101.2 | 114 | 0 |
| SCROLL_IN | HUDPREP | 15 | 103.1 | 112 | 0 |
| RUNNING | plain | 249 | 94.1 | 108 | 0 |
| RUNNING | HUDPREP+HUDFLUSH | 2 | 107.5 | 108 | 0 |
| EXPLODING | ROWBUILD | 3 | 88.0 | 99 | 0 |
| SCROLL_IN | NEWBLK | 60 | 66.7 | 75 | 0 |
| EXPLODING | plain | 1338 | 44.9 | 75 | 0 |
| SCROLL_IN | ROWBUILD | 195 | 62.8 | 74 | 0 |
| INTRO | ROWBUILD | 19 | 73.1 | 74 | 0 |
| EXPLODING | ROWWRITE | 3 | 57.0 | 60 | 0 |
| SCROLL_IN | ROWWRITE | 195 | 47.6 | 59 | 0 |
| GAME_OVER | HUDPREP | 3 | 54.3 | 56 | 0 |
| SCROLL_IN | HUDFLUSH | 14 | 55.0 | 55 | 0 |
| INTRO | ROWWRITE | 6 | 53.8 | 54 | 0 |
| GAME_OVER | HUDFLUSH | 3 | 48.3 | 50 | 0 |
| SCROLL_IN | plain | 692 | 35.0 | 48 | 0 |
| GAME_OVER | plain | 629 | 44.8 | 48 | 0 |
| INTRO | plain | 56 | 45.4 | 46 | 0 |

Worst iterations: 139@t2722(RUNNING,HUDPREP,spr=16), 138@t376(RUNNING,HUDPREP,spr=13), 133@t1261(RUNNING,HUDPREP,spr=11), 130@t2658(RUNNING,HUDPREP,spr=12), 130@t2686(RUNNING,ROWBUILD,spr=17), 130@t2688(RUNNING,ROWBUILD,spr=17), 130@t2697(RUNNING,NEWBLK,spr=21), 130@t2702(RUNNING,ROWBUILD,spr=18)

#### CGB cost per main-loop iteration (scanlines, budget 154)

| Mode | Work in that frame | Count | Avg | Max | Over budget |
|---|---|---|---|---|---|
| RUNNING | HUDPREP | 30 | 105.4 | 138 | 0 |
| RUNNING | ROWBUILD | 113 | 117.1 | 134 | 0 |
| RUNNING | NEWBLK | 22 | 119.6 | 130 | 0 |
| RUNNING | ROWWRITE | 124 | 103.1 | 129 | 0 |
| RUNNING | HUDFLUSH | 29 | 97.4 | 120 | 0 |
| SCROLL_IN | HUDPREP | 12 | 103.2 | 113 | 0 |
| RUNNING | NEWBLK+HUDFLUSH | 1 | 113.0 | 113 | 0 |
| RUNNING | plain | 430 | 91.7 | 108 | 0 |
| RUNNING | HUDPREP+HUDFLUSH | 3 | 107.7 | 108 | 0 |
| EXPLODING | ROWBUILD | 1 | 99.0 | 99 | 0 |
| EXPLODING | plain | 1150 | 45.0 | 81 | 0 |
| SCROLL_IN | NEWBLK | 52 | 66.7 | 75 | 0 |
| SCROLL_IN | ROWBUILD | 169 | 62.8 | 74 | 0 |
| INTRO | ROWBUILD | 17 | 72.9 | 74 | 0 |
| EXPLODING | ROWWRITE | 1 | 61.0 | 61 | 0 |
| SCROLL_IN | ROWWRITE | 169 | 49.1 | 59 | 0 |
| GAME_OVER | HUDPREP | 3 | 51.0 | 59 | 0 |
| INTRO | ROWWRITE | 6 | 54.5 | 55 | 0 |
| SCROLL_IN | HUDFLUSH | 12 | 55.0 | 55 | 0 |
| GAME_OVER | HUDFLUSH | 3 | 45.0 | 53 | 0 |
| GAME_OVER | plain | 747 | 42.7 | 51 | 0 |
| SCROLL_IN | plain | 600 | 35.0 | 48 | 0 |
| INTRO | plain | 53 | 45.4 | 46 | 0 |

Worst iterations: 138@t376(RUNNING,HUDPREP,spr=13), 134@t2341(RUNNING,ROWBUILD,spr=18), 133@t2343(RUNNING,ROWBUILD,spr=18), 132@t2359(RUNNING,ROWBUILD,spr=18), 131@t2297(RUNNING,HUDPREP,spr=12), 131@t2327(RUNNING,ROWBUILD,spr=17), 131@t2357(RUNNING,ROWBUILD,spr=18), 130@t2325(RUNNING,ROWBUILD,spr=17)
