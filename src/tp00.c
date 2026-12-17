#include "tperl.h"

























void vdec(Val *v)
{
    if (!v) return;
    if (--v->ref > 0) return;
    if (v->flg & 2) arr_dec((Arr *)(long)v->num);
    else if (v->flg & 4) hash_dec((Hash *)(long)v->num);
    else if (v->flg & 8) vdec((Val *)(long)v->num);
    hfree((char *)v);
}

int vtrue(Val *v)
{
    if (!v) return 0;
    if (v->len == 0) return 0;
    if (v->len == 1 && v->s[0] == '0') return 0;
    return 1;
}

long v_milli(Val *v)
{
    if (!v) return 0;
    if (v->flg & 1) return v->num;
    return v->num * 1000;
}

int v_numcmp(Val *a, Val *b)
{
    long x, y;
    if ((a && (a->flg & 1)) || (b && (b->flg & 1))) {
        x = v_milli(a); y = v_milli(b);
    } else {
        x = a ? a->num : 0;
        y = b ? b->num : 0;
    }
    if (x < y) return -1;
    if (x > y) return 1;
    return 0;
}

