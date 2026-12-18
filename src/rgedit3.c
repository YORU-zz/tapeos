/* rgedit3.c - RGEDIT MAP and SCEN modes.
 * Split from rgedit.c: map+scenario in the
 * main TU hit CC's per-file relocation cap
 * (measured 2026-12-18).  See src/rgedit.h. */
#include "rgedit.h"

/* ---- MAP mode: 30x32 tiles, 18-row window ---- */

int ed_map(void)
{
    int cx, cy, brush, k, x, y, top, n;
    cx = 15;
    cy = 0;
    brush = 1;
    for (;;) {
        top = cy - 9;
        if (top < 0)
            top = 0;
        if (top > VS_MAP_H - 18)
            top = VS_MAP_H - 18;
        rg_out("\r\nRGEDIT MAP X=");
        rg_num(cx);
        rg_out(" Y=");
        rg_num(cy);
        rg_out(" TILE=");
        rg_num(vs_get(VS_MAP_OFF + cy * VS_MAP_W + cx));
        rg_out(" BRUSH=");
        rg_num(brush);
        if (vs_dirty)
            rg_out(" *");
        rg_out("\r\nHJKL MOVE SPACE PAINT 0-9A-F BRUSH . ERASE S SAVE Q QUIT\r\n");
        for (y = top; y < top + 18; y++) {
            for (x = 0; x < VS_MAP_W; x++) {
                if (x == cx && y == cy) {
                    __cc_conout('@');
                } else {
                    n = vs_get(VS_MAP_OFF + y * VS_MAP_W + x);
                    __cc_conout(n == 0 ? '.' :
                                n < 10 ? '0' + n :
                                'A' + n - 10);
                }
            }
            rg_nl();
        }
        k = rg_key();
        if (k == 'q' || k == 'Q' || k == 27) {
            if (rg_quit_ask())
                return 0;
        } else if (k == 'h' || k == 0x1d) {
            if (cx > 0) cx--;
        } else if (k == 'l' || k == 0x1c) {
            if (cx < VS_MAP_W - 1) cx++;
        } else if (k == 'k' || k == 0x1e) {
            if (cy > 0) cy--;
        } else if (k == 'j' || k == 0x1f) {
            if (cy < VS_MAP_H - 1) cy++;
        } else if (k == ' ') {
            vs_put(VS_MAP_OFF + cy * VS_MAP_W + cx, brush);
            vs_dirty = 1;
        } else if (k == '.') {
            vs_put(VS_MAP_OFF + cy * VS_MAP_W + cx, 0);
            vs_dirty = 1;
        } else if (k >= '0' && k <= '9') {
            brush = k - '0';
        } else if (k >= 'a' && k <= 'f') {
            brush = k - 'a' + 10;
        } else if (k >= 'A' && k <= 'F') {
            brush = k - 'A' + 10;
        } else if (k == 's' || k == 'S') {
            if (vs_save(vs_name)) {
                rg_out("SAVED ");
                rg_out(vs_name);
                rg_nl();
            } else {
                rg_out("SAVE FAILED\r\n");
            }
        }
        if (k != 'q' && k != 'Q')
            rg_arm_clear();
    }
}

/* ---- SCEN mode: timed enemy spawns ---- */

static void scen_sort(void)
{
    int i, j, n, a, b, t;
    n = vs_scen_n();
    for (i = 0; i < n; i++) {
        for (j = i + 1; j < n; j++) {
            a = VS_SCEN_OFF + i * 4;
            b = VS_SCEN_OFF + j * 4;
            if (vs_get16(b) < vs_get16(a)) {
                t = vs_get16(a);
                vs_put16(a, vs_get16(b));
                vs_put16(b, t);
                t = vs_get(a + 2);
                vs_put(a + 2, vs_get(b + 2));
                vs_put(b + 2, t);
                t = vs_get(a + 3);
                vs_put(a + 3, vs_get(b + 3));
                vs_put(b + 3, t);
            }
        }
    }
}

int ed_scen(void)
{
    int cur, fld, k, i, off, n, v, d, top;
    cur = fld = 0;
    for (;;) {
        n = vs_scen_n();
        if (cur >= n)
            cur = n > 0 ? n - 1 : 0;
        top = cur - 7;
        if (top < 0)
            top = 0;
        rg_out("\r\nRGEDIT SCEN ");
        rg_num(n);
        rg_out("/64 JK SELECT HL FIELD +- ADJUST A ADD D DEL S SAVE Q QUIT");
        if (vs_dirty)
            rg_out(" *");
        rg_out("\r\n     TIME TYPE X\r\n");
        for (i = top; i < n && i < top + 16; i++) {
            off = VS_SCEN_OFF + i * 4;
            rg_out(i == cur ? "> " : "  ");
            rg_num(i);
            rg_out("  ");
            rg_num(vs_get16(off));
            rg_out(" ");
            rg_num(vs_get(off + 2));
            rg_out(" ");
            rg_num(vs_get(off + 3));
            rg_nl();
        }
        if (n == 0)
            rg_out("(NO EVENTS - A TO ADD)\r\n");
        rg_out("FIELD ");
        rg_out(fld == 0 ? "TIME" : fld == 1 ? "TYPE" : "X");
        rg_nl();
        k = rg_key();
        if (k == 'q' || k == 'Q' || k == 27) {
            if (rg_quit_ask())
                return 0;
        } else if (k == 'j' || k == 0x1f) {
            if (cur < n - 1) cur++;
        } else if (k == 'k' || k == 0x1e) {
            if (cur > 0) cur--;
        } else if (k == 'h' || k == 0x1d) {
            if (fld > 0) fld--;
        } else if (k == 'l' || k == 0x1c) {
            if (fld < 2) fld++;
        } else if ((k == '+' || k == '-' ||
                    k == '*' || k == '_' ||
                    k == '=' || k == ']' ||
                    k == '[') && n > 0) {
            d = (k == '+' || k == '*' ||
                 k == '=' || k == ']') ? 1 : -1;
            if (k == '*' || k == '_' ||
                k == ']' || k == '[')
                d = d * 10;
            off = VS_SCEN_OFF + cur * 4;
            if (fld == 0) {
                v = vs_get16(off);
                if (v < 0 || v > 32757)
                    v = 32757;  /* CC int is 16-bit */
                v = v + d * 10;
                if (v < 0) v = 0;
                vs_put16(off, v);
                scen_sort();
            } else if (fld == 1) {
                v = vs_get(off + 2) + (d > 0 ? 1 : -1);
                if (v < 0) v = 0;
                if (v > 2) v = 2;
                vs_put(off + 2, v);
            } else {
                v = vs_get(off + 3) + (d > 0 ? 1 : -1);
                if (v < 0) v = 0;
                if (v >= VS_MAP_W) v = VS_MAP_W - 1;
                vs_put(off + 3, v);
            }
            vs_dirty = 1;
        } else if (k == 'a' || k == 'A') {
            if (n < VS_SCEN_MAX) {
                off = VS_SCEN_OFF + n * 4;
                vs_put16(off, n > 0 ?
                         vs_get16(VS_SCEN_OFF +
                                  (n - 1) * 4) + 120 : 60);
                vs_put(off + 2, 0);
                vs_put(off + 3, 15);
                vs_put(7, n + 1);
                scen_sort();
                cur = n;
                vs_dirty = 1;
            }
        } else if (k == 'd' || k == 'D') {
            if (n > 0) {
                for (i = cur; i < n - 1; i++) {
                    off = VS_SCEN_OFF + i * 4;
                    vs_put16(off, vs_get16(off + 4));
                    vs_put(off + 2, vs_get(off + 6));
                    vs_put(off + 3, vs_get(off + 7));
                }
                vs_put(7, n - 1);
                vs_dirty = 1;
            }
        } else if (k == 's' || k == 'S') {
            if (vs_save(vs_name)) {
                rg_out("SAVED ");
                rg_out(vs_name);
                rg_nl();
            } else {
                rg_out("SAVE FAILED\r\n");
            }
        }
        if (k != 'q' && k != 'Q')
            rg_arm_clear();
    }
}

