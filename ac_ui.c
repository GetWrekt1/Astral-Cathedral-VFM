/* Astral Cathedral: fast console primitives on the VIBE FM 480 x 320 display. */
#include "ac_ui.h"
#include "vibe_gfx.h"

void ui_panel(int x, int y, int w, int h, int active)
{
    vg_round(x, y, w, h, 4, active ? C_ON_BG : C_PANEL);
    vg_rect(x + 2, y + 1, w - 4, 1, active ? C_AMBER : C_PANEL2);
    vg_frame(x, y, w, h, 1, active ? C_AMBER : C_RULE);
    vg_line((float)(x + 2), (float)(y + h - 1), (float)(x + w - 2), (float)(y + h - 1), 1.0f, C_RULE);
}

void ui_drawstop(int x, int y, int w, int h, const char *name, const char *sub, int on, uint32_t div_col)
{
    ui_panel(x, y, w, h, on);
    int cx = x + 22, cy = y + h / 2;
    vg_circle((float)cx, (float)cy, 15.0f, C_BG);
    vg_circle((float)cx, (float)cy, 13.0f, on ? C_AMBER : C_RULE);
    if (on) {
        vg_circle((float)(cx + 2), (float)cy, 10.0f, C_IVORY);
        vg_circle((float)(cx + 2), (float)cy, 4.0f, div_col ? div_col : C_AMBER);
    } else {
        vg_circle((float)cx, (float)cy, 10.0f, C_PANEL2);
        vg_circle((float)cx, (float)cy, 5.0f, C_BG);
    }
    char nb[25];
    int i = 0;
    while (name && name[i] && i < 24) {
        char c = name[i];
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        nb[i++] = c;
    }
    nb[i] = 0;
    vg_text(nb, x + 44, y + 5, VG_SMALL, on ? C_IVORY : C_STEEL, VG_LEFT);
    if (sub && sub[0]) vg_text(sub, x + 44, y + 19, VG_SMALL, on ? C_AMBER : C_DIM, VG_LEFT);
}

void ui_btn(int x, int y, int w, int h, const char *label, int state, uint32_t col)
{
    if (state) {
        vg_round(x, y, w, h, 3, col);
        vg_frame(x, y, w, h, 1, C_AMBER);
        vg_rect(x + 2, y + 1, w - 4, 1, C_IVORY);
        vg_text(label, x + w / 2, y + (h - 14) / 2, VG_BOLD, C_BG, VG_CENTER);
    } else {
        vg_round(x, y, w, h, 3, C_PANEL);
        vg_frame(x, y, w, h, 1, C_RULE);
        vg_rect(x + 2, y + 1, w - 4, 1, C_PANEL2);
        vg_text(label, x + w / 2, y + (h - 14) / 2, VG_BOLD, C_STEEL, VG_CENTER);
    }
}

void ui_gauge_bar(int x, int y, int w, int h, float t, uint32_t col)
{
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    vg_round(x, y, w, h, 3, C_BG);
    vg_frame(x, y, w, h, 1, C_RULE);
    int fw = (int)((float)(w - 2) * t);
    if (fw > 0) vg_round(x + 1, y + 1, fw, h - 2, 2, col);
    int px = x + 1 + fw;
    if (px > x + w - 2) px = x + w - 2;
    if (px < x + 1) px = x + 1;
    vg_rect(px - 1, y - 1, 3, h + 2, C_IVORY);
}
