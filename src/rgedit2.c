/* rgedit2.c - RGEDIT data layer and the
 * CHIP / SE / MUSIC modes.  Split from
 * rgedit.c: one TU would hit CC's per-file
 * relocation cap (the COBASE precedent).
 * See src/rgedit.h for the format summary. */
#include "rgedit.h"

int vs_dirty;
int vs_exists;
char vs_name[16];
/* vsdata last: with the big array first, CC
 * placed following globals past the module
 * SIZE (COBASE measured 2026-12-16) */
char vsdata[VS_SIZE];

int rg_slen(char *s)
{
    int n;
    n = 0;
    while (s[n])
        n++;
    return n;
}

int rg_seq(char *a, char *b)
{
    int i;
    i = 0;
    while (a[i] && a[i] == b[i])
        i++;
    return a[i] == b[i];
}

/* returns 0, for "return rg_out(...)" sites */
int rg_out(char *s)
{
    while (*s)
        __cc_conout(*s++ & 255);
    return 0;
}

int rg_nl(void)
{
    return rg_out("\r\n");
}

void rg_num(int n)
{
    if (n < 0) {
        __cc_conout('-');
        n = -n;
    }
    if (n >= 10)
        rg_num(n / 10);
    __cc_conout('0' + n % 10);
}

void rg_num2(int n)
{
    if (n < 10)
        __cc_conout('0');
    rg_num(n);
}

int vs_get(int off)
{
    return vsdata[off] & 255;
}

void vs_put(int off, int v)
{
    vsdata[off] = v & 255;
}

int vs_get16(int off)
{
    return vs_get(off) + 256 * vs_get(off + 1);
}

void vs_put16(int off, int v)
{
    /* shift, not /256: CC int is 16-bit, so a
     * negative sweep must sign-extend into
     * the high byte (measured: -20 saved as
     * 236,0 by the division form) */
    vs_put(off, v);
    vs_put(off + 1, v >> 8);
}

int vs_scen_n(void)
{
    return vs_get(7);
}

int vs_music_len(void)
{
    return vs_get16(10);
}

/* default chip glyphs 0..15 (8 bytes each);
 * chip 0 is the spare (map tile 0 = empty),
 * chips 1..15 are the map tiles */
static char chip_def[128] = {
    0,0,0,0,0,0,0,0,
    255,129,129,129,129,129,129,255,
    24,60,126,255,255,126,60,24,
    24,24,24,126,126,24,24,24,
    170,85,170,85,170,85,170,85,
    0,126,66,66,66,66,126,0,
    129,66,36,24,24,36,66,129,
    255,255,255,255,255,255,255,255,
    24,24,24,24,24,24,24,24,
    0,0,0,255,255,0,0,0,
    128,192,224,240,248,252,254,255,
    1,3,7,15,31,63,127,255,
    255,254,252,248,240,224,192,128,
    255,127,63,31,15,7,3,1,
    60,66,129,129,129,129,66,60,
    153,90,60,231,231,60,90,153
};

/* default SE parameters: the SEDRV presets
 * SHOOT / EXPLODE / PICKUP / HIT in the
 * parameter-block shape (spec 2.19):
 * period, sweep, length, volume, flags */
static int se_def[32] = {
    200, 30, 8, 12, 0, 0, 0, 0,
    8, 1, 30, 15, 1, 0, 0, 0,
    300, -20, 10, 12, 0, 0, 0, 0,
    4, 0, 6, 14, 1, 0, 0, 0
};

void vs_defaults(void)
{
    int i, x, y;
    char *mus;
    for (i = 0; i < VS_SIZE; i++)
        vsdata[i] = 0;
    vsdata[0] = 'V';
    vsdata[1] = 'S';
    vsdata[2] = 'D';
    vsdata[3] = '1';
    vs_put(4, 1);               /* version */
    vs_put(5, VS_MAP_W);
    vs_put(6, VS_MAP_H);
    vs_put(7, 8);               /* scenario events */
    vs_put(8, VS_CHIP_N);
    vs_put(9, VS_SE_N);
    /* map: side walls + sparse decoration */
    for (y = 0; y < VS_MAP_H; y++) {
        vs_put(VS_MAP_OFF + y * VS_MAP_W, 1);
        vs_put(VS_MAP_OFF + y * VS_MAP_W + 29, 1);
        if (y % 8 == 4) {
            vs_put(VS_MAP_OFF + y * VS_MAP_W + 7, 2);
            vs_put(VS_MAP_OFF + y * VS_MAP_W + 22, 2);
        }
        if (y % 8 == 0 && y > 0)
            vs_put(VS_MAP_OFF + y * VS_MAP_W + 15, 3);
    }
    /* scenario: time, type, x (sorted by time) */
    for (i = 0; i < 8; i++) {
        x = VS_SCEN_OFF + i * 4;
        vs_put16(x, 60 + i * 120);
        vs_put(x + 2, i % 3);
        vs_put(x + 3, 5 + (i * 7) % 21);
    }
    for (i = 0; i < VS_CHIP_N * 8; i++)
        vs_put(VS_CHIP_OFF + i, chip_def[i]);
    for (i = 0; i < VS_SE_N; i++) {
        x = VS_SE_OFF + i * 8;
        vs_put16(x, se_def[i * 8]);
        vs_put16(x + 2, se_def[i * 8 + 1] & 65535);
        vs_put16(x + 4, se_def[i * 8 + 2]);
        vs_put(x + 6, se_def[i * 8 + 3]);
        vs_put(x + 7, se_def[i * 8 + 4]);
    }
    mus = "T132 L8 O5 V10 C E G E A G E C D F A F G E D R";
    i = rg_slen(mus);
    vs_put16(10, i);
    for (x = 0; x < i; x++)
        vsdata[VS_MUS_OFF + x] = mus[x];
    vs_dirty = 1;
    vs_exists = 0;
}

/* 1 when the in-memory image is a valid VSD1 */
int vs_validate(void)
{
    int i, n, t, prev;
    if (vsdata[0] != 'V' || vsdata[1] != 'S' ||
        vsdata[2] != 'D' || vsdata[3] != '1')
        return 0;
    if (vs_get(4) != 1 || vs_get(5) != VS_MAP_W ||
        vs_get(6) != VS_MAP_H || vs_get(8) != VS_CHIP_N ||
        vs_get(9) != VS_SE_N)
        return 0;
    if (vs_scen_n() > VS_SCEN_MAX)
        return 0;
    if (vs_music_len() > VS_MUS_MAX)
        return 0;
    for (i = 0; i < VS_MAP_W * VS_MAP_H; i++)
        if (vs_get(VS_MAP_OFF + i) >= VS_CHIP_N)
            return 0;
    prev = -1;
    n = vs_scen_n();
    for (i = 0; i < n; i++) {
        t = vs_get16(VS_SCEN_OFF + i * 4);
        if (t < prev)
            return 0;
        prev = t;
        if (vs_get(VS_SCEN_OFF + i * 4 + 2) > 2)
            return 0;
        if (vs_get(VS_SCEN_OFF + i * 4 + 3) >= VS_MAP_W)
            return 0;
    }
    for (i = 0; i < VS_SE_N; i++) {
        t = VS_SE_OFF + i * 8;
        if (vs_get16(t + 4) < 1)
            return 0;
        if (vs_get(t + 6) > 15)
            return 0;
        if (vs_get(t + 7) & 254)
            return 0;
    }
    return 1;
}

/* load name into vsdata.  Returns 1 ok,
 * 0 no such file (vsdata untouched),
 * -1 bad format / short file. */
int vs_load(char *name)
{
    int i, c;
    if (!__cc_cfio_open(name, 'r'))
        return 0;
    for (i = 0; i < VS_SIZE; i++) {
        c = __cc_cfio_getc();
        if (c < 0) {
            __cc_cfio_close();
            return -1;
        }
        vsdata[i] = c;
    }
    __cc_cfio_close();
    if (!vs_validate())
        return -1;
    vs_dirty = 0;
    vs_exists = 1;
    return 1;
}

/* save vsdata to name.  1 ok, 0 fail.
 * Silent on success (82 / filter rule). */
int vs_save(char *name)
{
    int i, bad;
    if (!vs_validate())
        return 0;
    if (!__cc_cfio_open(name, 'w'))
        return 0;
    bad = 0;
    for (i = 0; i < VS_SIZE; i++)
        bad += __cc_cfio_putc(vsdata[i] & 255) < 0;
    bad += __cc_cfio_close() != 0;
    if (bad)
        return 0;
    vs_dirty = 0;
    vs_exists = 1;
    return 1;
}

int vs_checksum(void)
{
    int i, s;
    s = 0;
    for (i = 0; i < VS_SIZE; i++)
        s = (s + (vsdata[i] & 255) * (1 + i % 251)) % 65521;
    return s;
}

/* SHOW: the whole file as text (data output) */
int rg_show(void)
{
    int i, x, y, n;
    rg_out("VSDATA V1 MAP 30X32 SCEN ");
    rg_num(vs_scen_n());
    rg_out(" CHIP 16 SE 4 MUSIC ");
    rg_num(vs_music_len());
    rg_nl();
    for (y = 0; y < VS_MAP_H; y++) {
        for (x = 0; x < VS_MAP_W; x++) {
            n = vs_get(VS_MAP_OFF + y * VS_MAP_W + x);
            __cc_conout(n == 0 ? '.' :
                        n < 10 ? '0' + n : 'A' + n - 10);
        }
        rg_nl();
    }
    n = vs_scen_n();
    for (i = 0; i < n; i++) {
        x = VS_SCEN_OFF + i * 4;
        rg_out("SCEN ");
        rg_num(i);
        rg_out(" T=");
        rg_num(vs_get16(x));
        rg_out(" TYPE=");
        rg_num(vs_get(x + 2));
        rg_out(" X=");
        rg_num(vs_get(x + 3));
        rg_nl();
    }
    for (i = 0; i < VS_SE_N; i++) {
        x = VS_SE_OFF + i * 8;
        rg_out("SE ");
        rg_num(i);
        rg_out(" PERIOD=");
        rg_num(vs_get16(x));
        rg_out(" SWEEP=");
        n = vs_get16(x + 2);
        rg_num(n >= 32768 ? n - 65536 : n);
        rg_out(" LEN=");
        rg_num(vs_get16(x + 4));
        rg_out(" VOL=");
        rg_num(vs_get(x + 6));
        rg_out(" NOISE=");
        rg_num(vs_get(x + 7) & 1);
        rg_nl();
    }
    rg_out("MUSIC ");
    n = vs_music_len();
    for (i = 0; i < n; i++)
        __cc_conout(vsdata[VS_MUS_OFF + i] & 255);
    rg_nl();
    return 0;
}

/* TEST: defaults -> mutate every section ->
 * save -> reload -> compare.  Writes name
 * (default VSTEST, never VSDATA itself). */
int rg_test(char *name)
{
    int sum, ok;
    vs_defaults();
    vs_put(VS_MAP_OFF + 15, 7);
    vs_put(VS_SCEN_OFF + 3, 9);
    vs_put(VS_CHIP_OFF + 8, 0x5a);
    vs_put16(VS_SE_OFF, 123);
    vsdata[VS_MUS_OFF] = 'T';
    ok = vs_validate();
    sum = vs_checksum();
    if (!ok || !vs_save(name))
        return rg_out("RGEDIT TEST FAIL SAVE\r\n") + 1;
    vs_defaults();
    if (vs_load(name) != 1 || vs_checksum() != sum ||
        vs_get(VS_MAP_OFF + 15) != 7 ||
        vs_get(VS_SCEN_OFF + 3) != 9 ||
        vs_get(VS_CHIP_OFF + 8) != 0x5a ||
        vs_get16(VS_SE_OFF) != 123)
        return rg_out("RGEDIT TEST FAIL LOAD\r\n") + 1;
    rg_out("RGEDIT TEST PASS\r\n");
    return 0;
}

