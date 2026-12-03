/* test/gb/gb.h - minimal host-side mock of GBDK-2020 <gb/gb.h>.
 * Only used to syntax-check src/main.c and src/sound.c with a strict host
 * compiler (make test). It is NOT used for the real ROM build. */
#ifndef MOCK_GB_GB_H
#define MOCK_GB_GB_H

#include <stdint.h>

#define J_RIGHT 0x01
#define J_LEFT 0x02
#define J_UP 0x04
#define J_DOWN 0x08
#define J_A 0x10
#define J_B 0x20
#define J_SELECT 0x40
#define J_START 0x80

#define VBL_IFLAG 0x01
#define LCD_IFLAG 0x02
#define STATF_LYC 0x40
#define S_FLIPX 0x20
#define CGB_TYPE 0x11
#define CRITICAL

extern volatile uint8_t SCY_REG, BGP_REG, OBP0_REG, OBP1_REG, WX_REG, WY_REG;
extern volatile uint8_t STAT_REG, LYC_REG, LY_REG, VBK_REG, LCDC_REG;
extern volatile uint8_t NR10_REG, NR11_REG, NR12_REG, NR13_REG, NR14_REG;
extern volatile uint8_t NR21_REG, NR22_REG, NR23_REG, NR24_REG;
extern volatile uint8_t NR41_REG, NR42_REG, NR43_REG, NR44_REG;
extern volatile uint8_t NR50_REG, NR51_REG, NR52_REG;
extern volatile uint16_t sys_time;
extern uint8_t _cpu;

#define DISPLAY_OFF (LCDC_REG &= 0x7F)
#define DISPLAY_ON (LCDC_REG |= 0x80)
#define SHOW_BKG (LCDC_REG |= 0x01)
#define SHOW_WIN (LCDC_REG |= 0x20)
#define SHOW_SPRITES (LCDC_REG |= 0x02)
#define HIDE_SPRITES (LCDC_REG &= 0xFD)
#define SPRITES_8x8 (LCDC_REG &= 0xFB)

typedef struct OAM_item_t
{
    uint8_t y, x;
    uint8_t tile;
    uint8_t prop;
} OAM_item_t;
extern volatile struct OAM_item_t shadow_OAM[];

typedef void (*int_handler)(void);
void add_VBL(int_handler h);
void add_LCD(int_handler h);
void set_interrupts(uint8_t flags);
void enable_interrupts(void);
uint8_t joypad(void);
void vsync(void);
void set_bkg_data(uint8_t first_tile, uint8_t nb_tiles, const uint8_t *data);
void set_sprite_data(uint8_t first_tile, uint8_t nb_tiles, const uint8_t *data);
void set_bkg_tiles(uint8_t x, uint8_t y, uint8_t w, uint8_t h, const uint8_t *tiles);
void set_win_tiles(uint8_t x, uint8_t y, uint8_t w, uint8_t h, const uint8_t *tiles);
void set_sprite_tile(uint8_t nb, uint8_t tile);
void set_sprite_prop(uint8_t nb, uint8_t prop);
void move_sprite(uint8_t nb, uint8_t x, uint8_t y);

#endif
