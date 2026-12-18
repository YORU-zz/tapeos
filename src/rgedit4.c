/* rgedit4.c - RGEDIT CHIP / SE / MUSIC modes
 * and the shared interactive bits.  Split
 * from rgedit2.c: data layer plus three
 * modes hit CC's per-file relocation cap
 * (measured 2026-12-18).  See src/rgedit.h. */
#include "rgedit.h"

/* ---- shared interactive bits ---- */

int rg_key(void)
{
    return __cc_keyin() & 255;
}

/* q pressed: 1 = quit now, 0 = stay.
 * A dirty file needs q twice (RGCS rule). */
static int quit_arm;
int rg_quit_ask(void)
{
    if (!vs_dirty || quit_arm) {
        quit_arm = 0;
        return 1;
    }
    quit_arm = 1;
    rg_out("UNSAVED - Q AGAIN TO QUIT\r\n");
    return 0;
}

void rg_arm_clear(void)
{
    quit_arm = 0;
}

static int save_key(void)
{
    if (vs_save(vs_name)) {
        rg_out("SAVED ");
        rg_out(vs_name);
        rg_nl();
    } else {
        rg_out("SAVE FAILED\r\n");
    }
    return 0;
}

/* ---- CHIP mode: 8x8 glyph per chip ---- */

int ed_chip(void)
{
    int chip, cx, cy, k, x, y, b;
    chip = 1;
    cx = cy = 0;
    quit_arm = 0;
    for (;;) {
        rg_out("\r\nRGEDIT CHIP ");
        rg_num(chip);
        if (chip == 0)
            rg_out(" (SPARE)");
        rg_out(" HJKL MOVE SPACE TOGGLE N/P CHIP C CLEAR I INVERT S SAVE Q QUIT");
        if (vs_dirty)
            rg_out(" *");
        rg_nl();
        for (y = 0; y < 8; y++) {
            b = vs_get(VS_CHIP_OFF + chip * 8 + y);
            for (x = 0; x < 8; x++) {
                if (x == cx && y == cy)
                    __cc_conout('@');
                else
                    __cc_conout(b & (128 >> x) ? '#' : '.');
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
            if (cx < 7) cx++;
        } else if (k == 'k' || k == 0x1e) {
            if (cy > 0) cy--;
        } else if (k == 'j' || k == 0x1f) {
            if (cy < 7) cy++;
        } else if (k == ' ' || k == 'x') {
            b = vs_get(VS_CHIP_OFF + chip * 8 + cy);
            vs_put(VS_CHIP_OFF + chip * 8 + cy,
                   b ^ (128 >> cx));
            vs_dirty = 1;
        } else if (k == 'n') {
            chip = (chip + 1) % VS_CHIP_N;
        } else if (k == 'p') {
            chip = (chip + VS_CHIP_N - 1) % VS_CHIP_N;
        } else if (k == 'c') {
            for (y = 0; y < 8; y++)
                vs_put(VS_CHIP_OFF + chip * 8 + y, 0);
            vs_dirty = 1;
        } else if (k == 'i') {
            for (y = 0; y < 8; y++) {
                b = vs_get(VS_CHIP_OFF + chip * 8 + y);
                vs_put(VS_CHIP_OFF + chip * 8 + y, b ^ 255);
            }
            vs_dirty = 1;
        } else if (k == 's' || k == 'S') {
            save_key();
        }
        if (k != 'q' && k != 'Q')
            quit_arm = 0;
    }
}

/* ---- SE mode: 4 parameter blocks ---- */

static char *se_field = "PERIOD\0SWEEP\0LEN\0VOL\0NOISE";

int ed_se(void)
{
    int slot, fld, k, i, off, v, d;
    char *p;
    slot = fld = 0;
    quit_arm = 0;
    for (;;) {
        rg_out("\r\nRGEDIT SE JK SLOT HL FIELD +- ADJUST (SHIFT=10X) S SAVE Q QUIT");
        if (vs_dirty)
            rg_out(" *");
        rg_nl();
        rg_out("     PERIOD SWEEP LEN VOL NOISE\r\n");
        for (i = 0; i < VS_SE_N; i++) {
            off = VS_SE_OFF + i * 8;
            rg_out(i == slot ? "> " : "  ");
            rg_num(i);
            rg_out("  ");
            rg_num(vs_get16(off));
            rg_out(" ");
            v = vs_get16(off + 2);
            rg_num(v >= 32768 ? v - 65536 : v);
            rg_out(" ");
            rg_num(vs_get16(off + 4));
            rg_out(" ");
            rg_num(vs_get(off + 6));
            rg_out(" ");
            rg_num(vs_get(off + 7) & 1);
            rg_nl();
        }
        p = se_field;
        for (i = 0; i < fld; i++) {
            while (*p)
                p++;
            p++;
        }
        rg_out("FIELD ");
        rg_out(p);
        rg_nl();
        k = rg_key();
        if (k == 'q' || k == 'Q' || k == 27) {
            if (rg_quit_ask())
                return 0;
        } else if (k == 'j' || k == 0x1f) {
            if (slot < VS_SE_N - 1) slot++;
        } else if (k == 'k' || k == 0x1e) {
            if (slot > 0) slot--;
        } else if (k == 'h' || k == 0x1d) {
            if (fld > 0) fld--;
        } else if (k == 'l' || k == 0x1c) {
            if (fld < 4) fld++;
        } else if (k == '+' || k == '-' ||
                   k == '*' || k == '_' ||
                   k == '=' || k == ']' ||
                   k == '[') {
            d = (k == '+' || k == '*' ||
                 k == '=' || k == ']') ? 1 : -1;
            if (k == '*' || k == '_' ||
                k == ']' || k == '[')
                d = d * 10;
            off = VS_SE_OFF + slot * 8;
            if (fld == 0) {
                v = vs_get16(off) + d * 10;
                if (v < 1) v = 1;
                if (v > 4095) v = 4095;
                vs_put16(off, v);
            } else if (fld == 1) {
                v = vs_get16(off + 2);
                if (v >= 32768) v = v - 65536;
                v = v + d;
                if (v < -500) v = -500;
                if (v > 500) v = 500;
                vs_put16(off + 2, v & 65535);
            } else if (fld == 2) {
                v = vs_get16(off + 4) + d;
                if (v < 1) v = 1;
                if (v > 600) v = 600;
                vs_put16(off + 4, v);
            } else if (fld == 3) {
                v = vs_get(off + 6) + d;
                if (v < 0) v = 0;
                if (v > 15) v = 15;
                vs_put(off + 6, v);
            } else {
                vs_put(off + 7, (vs_get(off + 7) & 1) ^ 1);
            }
            vs_dirty = 1;
        } else if (k == 's' || k == 'S') {
            save_key();
        }
        if (k != 'q' && k != 'Q')
            quit_arm = 0;
    }
}

/* ---- MUSIC mode: MML text ---- */

int ed_music(void)
{
    int k, i, n;
    char line[128];
    quit_arm = 0;
    for (;;) {
        rg_out("\r\nRGEDIT MUSIC E EDIT A APPEND C CLEAR S SAVE Q QUIT");
        if (vs_dirty)
            rg_out(" *");
        rg_nl();
        n = vs_music_len();
        for (i = 0; i < n; i++) {
            __cc_conout(vsdata[VS_MUS_OFF + i] & 255);
            if (i % 60 == 59)
                rg_nl();
        }
        rg_nl();
        rg_out("LEN ");
        rg_num(n);
        rg_out("/256\r\n");
        k = rg_key();
        if (k == 'q' || k == 'Q' || k == 27) {
            if (rg_quit_ask())
                return 0;
        } else if (k == 'e' || k == 'E') {
            rg_out("MML> ");
            n = __cc_getlin(line, 127);
            if (n < 0)
                n = 0;
            line[n] = 0;
            for (i = 0; i < VS_MUS_MAX; i++)
                vsdata[VS_MUS_OFF + i] = 0;
            for (i = 0; i < n && i < VS_MUS_MAX; i++)
                vsdata[VS_MUS_OFF + i] = line[i];
            vs_put16(10, n < VS_MUS_MAX ? n : VS_MUS_MAX);
            vs_dirty = 1;
        } else if (k == 'a' || k == 'A') {
            rg_out("MML+ ");
            n = __cc_getlin(line, 127);
            if (n < 0)
                n = 0;
            line[n] = 0;
            i = vs_music_len();
            if (i > 0 && i < VS_MUS_MAX)
                vsdata[VS_MUS_OFF + i++] = ' ';
            for (k = 0; k < n && i < VS_MUS_MAX; k++)
                vsdata[VS_MUS_OFF + i++] = line[k];
            vs_put16(10, i);
            vs_dirty = 1;
        } else if (k == 'c' || k == 'C') {
            for (i = 0; i < VS_MUS_MAX; i++)
                vsdata[VS_MUS_OFF + i] = 0;
            vs_put16(10, 0);
            vs_dirty = 1;
        } else if (k == 's' || k == 'S') {
            save_key();
        }
        if (k != 'q' && k != 'Q')
            quit_arm = 0;
    }
}
