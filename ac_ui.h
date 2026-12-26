/* Astral Cathedral: shared palette, rectangles and console drawing primitives. */
#ifndef AC_UI_H
#define AC_UI_H

#include <stdint.h>

#define C_BG      0x120E0Bu
#define C_PANEL   0x1D1713u
#define C_PANEL2  0x2A211Bu
#define C_RULE    0x463829u
#define C_IVORY   0xF2E9D8u
#define C_STEEL   0xB09F89u
#define C_DIM     0x6E5F4Eu
#define C_AMBER   0xD8A448u
#define C_ROSE    0xB85449u
#define C_COOL    0x699E9Bu
#define C_ON_BG   0x33281Cu

struct ui_rect {
    int x, y, w, h;
};

void ui_panel(int x, int y, int w, int h, int active);
void ui_drawstop(int x, int y, int w, int h, const char *name, const char *sub, int on, uint32_t div_col);
void ui_btn(int x, int y, int w, int h, const char *label, int state, uint32_t col);
void ui_gauge_bar(int x, int y, int w, int h, float t, uint32_t col);

#endif
