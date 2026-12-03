/* src/sound.h - DMG APU sound effects driven by GameState events */
#ifndef SOUND_H
#define SOUND_H

#include <stdint.h>
#include "game_logic.h"

void sound_init(void);
/* Call once per frame (after the VBlank VRAM work). Only writes APU registers. */
void sound_update(const GameState *g);

#endif
