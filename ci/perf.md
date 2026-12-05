### Frame timing (PyBoy, 3600 frames of scripted play per mode)

| Mode | Loop frames | Lag frames (stutter) | Latest finish scanline | Frames ending in VBlank |
|---|---|---|---|---|
| DMG | 3756 | 0 | 128 / 143 | 0 |
| CGB | 3755 | 0 | 127 / 143 | 0 |

Result: **no lag frames**

#### DMG cost per main-loop iteration (scanlines, budget 154)

| Mode | Work in that frame | Count | Avg | Max | Over budget |
|---|---|---|---|---|---|
| RUNNING | HUDPREP | 26 | 101.9 | 135 | 0 |
| RUNNING | NEWBLK | 16 | 121.1 | 129 | 0 |
| RUNNING | ROWBUILD | 91 | 116.0 | 129 | 0 |
| RUNNING | HUDFLUSH | 25 | 96.8 | 123 | 0 |
| RUNNING | NEWBLK+HUDFLUSH | 1 | 122.0 | 122 | 0 |
| SCROLL_IN | HUDPREP | 15 | 104.5 | 113 | 0 |
| RUNNING | ROWWRITE | 104 | 99.8 | 112 | 0 |
| RUNNING | plain | 249 | 92.5 | 105 | 0 |
| RUNNING | HUDPREP+HUDFLUSH | 2 | 104.0 | 105 | 0 |
| EXPLODING | ROWBUILD | 3 | 90.3 | 102 | 0 |
| EXPLODING | plain | 1338 | 46.4 | 78 | 0 |
| SCROLL_IN | NEWBLK | 60 | 68.2 | 76 | 0 |
| SCROLL_IN | ROWBUILD | 195 | 64.0 | 76 | 0 |
| INTRO | ROWBUILD | 19 | 74.8 | 76 | 0 |
| EXPLODING | ROWWRITE | 3 | 58.7 | 62 | 0 |
| SCROLL_IN | ROWWRITE | 195 | 49.5 | 60 | 0 |
| GAME_OVER | HUDPREP | 3 | 56.3 | 58 | 0 |
| SCROLL_IN | HUDFLUSH | 14 | 57.0 | 57 | 0 |
| INTRO | ROWWRITE | 6 | 55.0 | 55 | 0 |
| GAME_OVER | HUDFLUSH | 3 | 49.3 | 51 | 0 |
| SCROLL_IN | plain | 692 | 36.7 | 49 | 0 |
| GAME_OVER | plain | 629 | 46.4 | 49 | 0 |
| INTRO | plain | 54 | 46.8 | 47 | 0 |

Worst iterations: 135@t2722(RUNNING,HUDPREP,spr=16), 134@t376(RUNNING,HUDPREP,spr=13), 130@t1261(RUNNING,HUDPREP,spr=11), 129@t2697(RUNNING,NEWBLK,spr=21), 129@t2702(RUNNING,ROWBUILD,spr=18), 129@t2714(RUNNING,ROWBUILD,spr=18), 128@t2688(RUNNING,ROWBUILD,spr=17), 128@t2698(RUNNING,ROWBUILD,spr=21)

#### CGB cost per main-loop iteration (scanlines, budget 154)

| Mode | Work in that frame | Count | Avg | Max | Over budget |
|---|---|---|---|---|---|
| RUNNING | HUDPREP | 30 | 103.0 | 134 | 0 |
| RUNNING | ROWBUILD | 113 | 115.5 | 130 | 0 |
| RUNNING | NEWBLK | 22 | 118.2 | 129 | 0 |
| RUNNING | ROWWRITE | 124 | 101.4 | 126 | 0 |
| RUNNING | HUDFLUSH | 29 | 96.1 | 118 | 0 |
| SCROLL_IN | HUDPREP | 12 | 104.4 | 114 | 0 |
| RUNNING | NEWBLK+HUDFLUSH | 1 | 114.0 | 114 | 0 |
| RUNNING | plain | 430 | 90.2 | 105 | 0 |
| RUNNING | HUDPREP+HUDFLUSH | 3 | 104.3 | 105 | 0 |
| EXPLODING | ROWBUILD | 1 | 102.0 | 102 | 0 |
| EXPLODING | plain | 1150 | 46.7 | 83 | 0 |
| SCROLL_IN | NEWBLK | 52 | 68.2 | 76 | 0 |
| INTRO | ROWBUILD | 17 | 74.6 | 76 | 0 |
| SCROLL_IN | ROWBUILD | 169 | 64.0 | 75 | 0 |
| EXPLODING | ROWWRITE | 1 | 63.0 | 63 | 0 |
| SCROLL_IN | ROWWRITE | 169 | 50.7 | 61 | 0 |
| GAME_OVER | HUDPREP | 3 | 53.0 | 61 | 0 |
| SCROLL_IN | HUDFLUSH | 12 | 58.0 | 58 | 0 |
| INTRO | ROWWRITE | 6 | 56.0 | 56 | 0 |
| GAME_OVER | HUDFLUSH | 3 | 46.0 | 54 | 0 |
| GAME_OVER | plain | 747 | 43.7 | 53 | 0 |
| SCROLL_IN | plain | 600 | 36.7 | 49 | 0 |
| INTRO | plain | 50 | 46.8 | 47 | 0 |

Worst iterations: 134@t376(RUNNING,HUDPREP,spr=13), 130@t2341(RUNNING,ROWBUILD,spr=18), 130@t2343(RUNNING,ROWBUILD,spr=18), 129@t2336(RUNNING,NEWBLK,spr=21), 128@t2327(RUNNING,ROWBUILD,spr=17), 128@t2337(RUNNING,ROWBUILD,spr=21), 128@t2352(RUNNING,NEWBLK,spr=21), 128@t2357(RUNNING,ROWBUILD,spr=18)
