/* thsp7.c - Tiny HSP variables and values
 * (split from thsp.c: CC relocation cap) */
#include "thsp.h"

/* ---- variables ---- */
int find_var(char *name)
{
    int i;
    for (i = 0; i < nvar; i++)
        if (s_eq(varname[i], name)) return i;
    return -1;
}
int var_elem_count(int vi)
{
    return vardim1[vi] * vardim2[vi];
}
void var_alloc(int vi, int type, int d1, int d2)
{
    int n;
    int i;
    if (d1 < 1) d1 = 1;
    if (d2 < 1) d2 = 1;
    n = d1 * d2;
    vartype[vi] = type;
    vardim1[vi] = d1;
    vardim2[vi] = d2;
    if (type == 0) {
        if (nintpool + n > MAXINTPOOL) {
            seterr("int pool full");
            n = MAXINTPOOL - nintpool;
            if (n < 1) n = 1;
            vardim1[vi] = n;
            vardim2[vi] = 1;
        }
        varoff[vi] = nintpool;
        for (i = 0; i < n; i++)
            intpool[nintpool + i] = 0;
        nintpool += n;
    } else {
        if (nstrpool + n > MAXSTRSLOT) {
            seterr("string pool full");
            n = MAXSTRSLOT - nstrpool;
            if (n < 1) n = 1;
            vardim1[vi] = n;
            vardim2[vi] = 1;
        }
        varoff[vi] = nstrpool;
        for (i = 0; i < n; i++)
            strpool[nstrpool + i][0] = 0;
        nstrpool += n;
    }
}
int get_var(char *name)
{
    int vi;
    vi = find_var(name);
    if (vi >= 0) return vi;
    if (nvar >= MAXVAR) {
        seterr("too many variables");
        return 0;
    }
    vi = nvar;
    nvar++;
    s_copy(varname[vi], name, VARNAMELEN);
    var_alloc(vi, 0, 1, 1);
    return vi;
}
int var_index(int vi, int i, int j)
{
    int idx;
    if (i < 0) i = 0;
    if (j < 0) j = 0;
    if (i >= vardim1[vi]) i = vardim1[vi] - 1;
    if (j >= vardim2[vi]) j = vardim2[vi] - 1;
    idx = j * vardim1[vi] + i;
    return idx;
}
int var_get_int(int vi, int idx)
{
    if (vartype[vi] != 0) return 0;
    return intpool[varoff[vi] + idx];
}
char *var_get_str(int vi, int idx)
{
    if (vartype[vi] != 1) return "";
    return strpool[varoff[vi] + idx];
}
void var_set_int(int vi, int idx, int v)
{
    if (vartype[vi] != 0) {
        /* HSP: assigning int to string var
           converts the variable */
        if (var_elem_count(vi) == 1) {
            var_alloc(vi, 0, 1, 1);
        } else {
            return;
        }
    }
    intpool[varoff[vi] + idx] = norm16(v);
}
void var_set_str(int vi, int idx, char *s)
{
    if (vartype[vi] != 1) {
        if (var_elem_count(vi) == 1) {
            var_alloc(vi, 1, 1, 1);
        } else {
            return;
        }
    }
    s_copy(strpool[varoff[vi] + idx], s, STRSLOTSZ);
}

/* ---- value stack ---- */
void val_push_int(int v)
{
    if (nval >= MAXVAL) { seterr("value stack"); return; }
    valtype[nval] = 0;
    valint[nval] = norm16(v);
    valstr[nval][0] = 0;
    nval++;
}
void val_push_str(char *s)
{
    if (nval >= MAXVAL) { seterr("value stack"); return; }
    valtype[nval] = 1;
    valint[nval] = 0;
    s_copy(valstr[nval], s, VALSTRSZ);
    nval++;
}
static void int_to_str(int v, char *buf, int cap)
{
    char b[16];
    int i;
    int neg;
    unsigned int u;
    neg = 0;
    u = (unsigned int)v;
    if (v < 0) { neg = 1; u = (unsigned int)(-v); }
    i = 15;
    b[i] = 0;
    if (u == 0) { i--; b[i] = '0'; }
    while (u > 0) {
        i--;
        b[i] = '0' + (int)(u % 10);
        u = u / 10;
    }
    if (neg) { i--; b[i] = '-'; }
    s_copy(buf, &b[i], cap);
}
void val_to_str(int vi2, char *buf, int cap)
{
    if (valtype[vi2] == 1) s_copy(buf, valstr[vi2], cap);
    else int_to_str(valint[vi2], buf, cap);
}
int val_pop_int(void)
{
    int v;
    char buf[VALSTRSZ];
    if (nval <= 0) return 0;
    nval--;
    if (valtype[nval] == 0) return valint[nval];
    s_copy(buf, valstr[nval], VALSTRSZ);
    v = 0;
    {
        int i;
        int neg;
        i = 0;
        neg = 0;
        if (buf[i] == '-') { neg = 1; i++; }
        else if (buf[i] == '+') i++;
        while (buf[i] >= '0' && buf[i] <= '9') {
            v = v * 10 + buf[i] - '0';
            i++;
        }
        if (neg) v = -v;
    }
    return norm16(v);
}
void val_pop_str(char *buf, int cap)
{
    if (nval <= 0) { buf[0] = 0; return; }
    nval--;
    val_to_str(nval, buf, cap);
}
int find_label(char *name)
{
    int i;
    for (i = 0; i < nlabel; i++)
        if (s_eq(labname[i], name)) return i;
    return -1;
}
int find_func(char *name)
{
    int i;
    for (i = 0; i < nfunc; i++)
        if (s_eq(funcname[i], name)) return i;
    return -1;
}
int find_define(char *name)
{
    int i;
    for (i = 0; i < ndefine; i++)
        if (s_eq(defname[i], name)) return i;
    return -1;
}
void delay_ms(int ms)
{
    int i;
    int j;
    int sink;
#ifdef TH_HOST
    (void)ms;
    return;
#else
    sink = 0;
    for (i = 0; i < ms; i++)
        for (j = 0; j < 220; j++)
            sink += j;
    if (sink == 12345) out_s("");
#endif
}
