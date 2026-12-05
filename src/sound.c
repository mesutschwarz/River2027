/* src/sound.c
 *
 * Game Boy (DMG APU) sound effects for River Raid GB.
 *
 * The original Atari 2600 DoSound routine was never fully analysed in this
 * project, so these effects are a Game Boy-native approximation of the
 * same events (engine pitch follows speed, missile "pew", explosions,
 * refuel tone, low-fuel warning, bonus life):
 *
 *   CH1 (square + sweep): missile fire, bonus life
 *   CH2 (square)        : refuel tone, low-fuel warning beep
 *   CH4 (noise)         : engine hum (pitch from speed_y), explosions
 *
 * Only APU registers are written here (no VRAM), at most a few bytes per
 * frame, so it is safe to call at any point of the frame.
 */
#include <gb/gb.h>
#include "sound.h"

#define ENGINE_VOLUME 0x20 /* NR42: volume 2, no envelope */
#define LOW_FUEL_LEVEL CFG_LOW_FUEL_WARNING /* config.h */

static uint8_t engine_on;
static uint8_t engine_nr43;
static uint8_t noise_timer;
static uint8_t snd_frame;

/* NR43 noise settings for speed_y >> 6 (0..3): faster = higher pitch */
static const uint8_t ENGINE_NR43[4] = {0x67, 0x66, 0x56, 0x46};

static void engine_start(uint8_t nr43)
{
    NR42_REG = ENGINE_VOLUME;
    NR43_REG = nr43;
    NR44_REG = 0x80; /* trigger, no length */
    engine_nr43 = nr43;
    engine_on = 1;
}

static void engine_stop(void)
{
    NR42_REG = 0x00; /* DAC off -> channel silent */
    NR44_REG = 0x80;
    engine_on = 0;
}

static void noise_burst(uint8_t nr42, uint8_t nr43, uint8_t frames)
{
    NR42_REG = nr42;
    NR43_REG = nr43;
    NR44_REG = 0x80;
    noise_timer = frames;
    engine_on = 0; /* engine restarts when the burst ends */
}

static void sfx_fire(void)
{
    NR10_REG = 0x2B; /* sweep time 2, decrease, shift 3 */
    NR11_REG = 0x80; /* 50% duty */
    NR12_REG = 0xC1; /* volume 12, decrease, period 1 */
    NR13_REG = 0xD0;
    NR14_REG = 0x86; /* trigger, freq 0x6D0 */
}

static void sfx_bonus_life(void)
{
    NR10_REG = 0x15; /* sweep time 1, increase, shift 5 */
    NR11_REG = 0x80;
    NR12_REG = 0xF3;
    NR13_REG = 0x00;
    NR14_REG = 0x85;
}

static void sfx_tone_ch2(uint16_t freq, uint8_t duty, uint8_t env)
{
    NR21_REG = duty;
    NR22_REG = env;
    NR23_REG = (uint8_t)(freq & 0xFF);
    NR24_REG = (uint8_t)(0x80 | ((freq >> 8) & 0x07));
}

void sound_init(void)
{
    NR52_REG = 0x80; /* APU on */
    NR50_REG = 0x77; /* max master volume */
    NR51_REG = 0xFF; /* all channels to both outputs */
    engine_on = 0;
    engine_nr43 = 0;
    noise_timer = 0;
    snd_frame = 0;
}

void sound_update(const GameState *g)
{
    uint8_t ev = g->sfx_events;
    uint8_t mode = g->game_mode;
    uint8_t flying;
    uint8_t nr43;

    snd_frame++;

    flying = (uint8_t)(!g->attract &&
                       (mode == MODE_RUNNING ||
                        (mode > MODE_INTRO_SCROLL && mode <= MODE_SCROLL_IN)));

    /* --- CH4: explosions take priority over the engine --- */
    if (ev & SFX_JET_CRASH)
    {
        noise_burst(0xF5, 0x76, 60);
    }
    else if (ev & SFX_BRIDGE_HIT)
    {
        noise_burst(0xF4, 0x65, 40);
    }
    else if (ev & SFX_ENEMY_HIT)
    {
        noise_burst(0xC3, 0x55, 24);
    }

    if (noise_timer)
    {
        noise_timer--;
    }
    else if (flying)
    {
        nr43 = ENGINE_NR43[g->speed_y >> 6];
        if (!engine_on)
        {
            engine_start(nr43);
        }
        else if (nr43 != engine_nr43)
        {
            NR43_REG = nr43; /* pitch change without retrigger */
            engine_nr43 = nr43;
        }
    }
    else if (engine_on)
    {
        engine_stop();
    }

    /* --- CH1: missile / bonus life --- */
    if (ev & SFX_BONUS_LIFE)
    {
        sfx_bonus_life();
    }
    else if (ev & SFX_FIRE)
    {
        sfx_fire();
    }

    /* --- CH2: refuel tone or low-fuel warning --- */
    if (g->refueling)
    {
        if ((snd_frame & 0x03) == 0)
        {
            sfx_tone_ch2((uint16_t)(0x500U + ((uint16_t)g->fuel_hi << 1)), 0x80, 0x71);
        }
    }
    else if (mode == MODE_RUNNING && g->fuel_hi < LOW_FUEL_LEVEL)
    {
        if ((snd_frame & 0x1F) == 0)
        {
            sfx_tone_ch2(0x700U, 0x40, 0x92);
        }
    }
}
