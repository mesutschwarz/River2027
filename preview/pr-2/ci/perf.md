### Frame timing (PyBoy, 3600 frames of scripted play per mode)

| Mode | Loop frames | Lag frames (stutter) | Latest finish scanline | Frames ending in VBlank |
|---|---|---|---|---|
| DMG | 3755 | 3 | 143 / 143 | 0 |
| CGB | 3767 | 3 | 143 / 143 | 1 |

Result: **3 lag frame(s) detected**

#### DMG cost per main-loop iteration (scanlines, budget 154)

| Mode | Work in that frame | Count | Avg | Max | Over budget |
|---|---|---|---|---|---|
| RUNNING | ROWBUILD+ROWWRITE | 65 | 133.0 | 161 | 1 |
| RUNNING | HUDPREP+ROWWRITE | 13 | 110.4 | 150 | 0 |
| RUNNING | NEWBLK | 16 | 134.2 | 148 | 0 |
| RUNNING | ROWBUILD | 17 | 130.6 | 147 | 0 |
| RUNNING | HUDFLUSH | 28 | 103.0 | 136 | 0 |
| RUNNING | ROWWRITE | 15 | 110.6 | 130 | 0 |
| RUNNING | plain | 343 | 103.5 | 124 | 0 |
| RUNNING | NEWBLK+HUDFLUSH | 1 | 124.0 | 124 | 0 |
| RUNNING | HUDPREP | 15 | 111.5 | 115 | 0 |
| SCROLL_IN | HUDPREP | 15 | 102.8 | 112 | 0 |
| SCROLL_IN | ROWBUILD+ROWWRITE | 150 | 75.7 | 91 | 0 |
| INTRO | ROWBUILD+ROWWRITE | 17 | 90.4 | 91 | 0 |
| EXPLODING | ROWWRITE | 1 | 88.0 | 88 | 0 |
| EXPLODING | plain | 1343 | 52.7 | 85 | 0 |
| SCROLL_IN | NEWBLK | 60 | 71.0 | 83 | 0 |
| SCROLL_IN | ROWBUILD | 60 | 68.5 | 82 | 0 |
| GAME_OVER | HUDPREP | 3 | 60.3 | 65 | 0 |
| INTRO | ROWWRITE | 2 | 62.0 | 62 | 0 |
| GAME_OVER | HUDFLUSH | 3 | 53.7 | 59 | 0 |
| SCROLL_IN | ROWWRITE | 45 | 50.0 | 58 | 0 |
| GAME_OVER | plain | 627 | 49.5 | 57 | 0 |
| SCROLL_IN | plain | 827 | 37.9 | 56 | 0 |
| SCROLL_IN | HUDFLUSH | 14 | 55.0 | 55 | 0 |
| INTRO | plain | 62 | 53.2 | 54 | 0 |

Worst iterations: 161@t2719(RUNNING,ROWBUILD+ROWWRITE,spr=16), 150@t372(RUNNING,HUDPREP+ROWWRITE,spr=13), 149@t2700(RUNNING,ROWBUILD+ROWWRITE,spr=18), 149@t2702(RUNNING,ROWBUILD+ROWWRITE,spr=18), 148@t2697(RUNNING,NEWBLK,spr=21), 147@t1257(RUNNING,HUDPREP+ROWWRITE,spr=11), 147@t2698(RUNNING,ROWBUILD,spr=21), 147@t2714(RUNNING,NEWBLK,spr=21)

#### CGB cost per main-loop iteration (scanlines, budget 154)

| Mode | Work in that frame | Count | Avg | Max | Over budget |
|---|---|---|---|---|---|
| RUNNING | ROWBUILD+ROWWRITE | 47 | 131.2 | 159 | 1 |
| RUNNING | HUDPREP+ROWWRITE | 10 | 105.0 | 150 | 0 |
| RUNNING | NEWBLK | 12 | 127.8 | 139 | 0 |
| RUNNING | ROWBUILD | 12 | 124.4 | 136 | 0 |
| RUNNING | HUDPREP | 16 | 113.3 | 131 | 0 |
| RUNNING | HUDFLUSH | 26 | 102.6 | 129 | 0 |
| RUNNING | plain | 376 | 99.8 | 114 | 0 |
| RUNNING | ROWWRITE | 13 | 106.8 | 114 | 0 |
| SCROLL_IN | HUDPREP | 12 | 102.8 | 112 | 0 |
| EXPLODING | plain | 1152 | 53.6 | 92 | 0 |
| INTRO | ROWBUILD+ROWWRITE | 15 | 90.3 | 91 | 0 |
| SCROLL_IN | ROWBUILD+ROWWRITE | 130 | 76.2 | 90 | 0 |
| SCROLL_IN | NEWBLK | 52 | 71.0 | 83 | 0 |
| SCROLL_IN | ROWBUILD | 52 | 68.6 | 82 | 0 |
| GAME_OVER | HUDPREP | 3 | 59.3 | 65 | 0 |
| SCROLL_IN | ROWWRITE | 39 | 50.9 | 63 | 0 |
| INTRO | ROWWRITE | 2 | 62.0 | 62 | 0 |
| GAME_OVER | HUDFLUSH | 3 | 53.0 | 59 | 0 |
| GAME_OVER | plain | 994 | 50.4 | 57 | 0 |
| SCROLL_IN | plain | 717 | 37.9 | 56 | 0 |
| SCROLL_IN | HUDFLUSH | 12 | 55.0 | 55 | 0 |
| INTRO | plain | 61 | 53.2 | 54 | 0 |

Worst iterations: 159@t386(RUNNING,ROWBUILD+ROWWRITE,spr=17), 150@t372(RUNNING,HUDPREP+ROWWRITE,spr=13), 150@t389(RUNNING,ROWBUILD+ROWWRITE,spr=13), 143@t371(RUNNING,ROWBUILD+ROWWRITE,spr=13), 142@t388(RUNNING,ROWBUILD+ROWWRITE,spr=13), 141@t2876(RUNNING,ROWBUILD+ROWWRITE,spr=14), 141@t2877(RUNNING,ROWBUILD+ROWWRITE,spr=14), 140@t351(RUNNING,ROWBUILD+ROWWRITE,spr=14)
