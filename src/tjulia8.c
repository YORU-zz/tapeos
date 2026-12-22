/* tjulia8.c - Tiny Julia values/print/vars */
#include "tjulia.h"
/* ---- values ---- */
void push_val(int t, int a, int b)
{
    if (vsp >= MAXSTACKV) {
        seterr("value stack overflow");
        return;
    }
    vst[vsp] = t;
    vsa[vsp] = a;
    vsb[vsp] = b;
    vsname[vsp] = -1;
    vsp++;
}
void push_int(int v) { push_val(V_INT, v, 0); }
void push_bool(int v) { push_val(V_BOOL, v ? 1 : 0, 0); }
void push_nothing(void) { push_val(V_NOTHING, 0, 0); }
int spool_add(char *s, int len)
{
    int i, off;
    /* intern identical strings (loop re-parse) */
    off = 0;
    while (off < spoolused) {
        if (s_len(&spool[off]) == len) {
            int same;
            same = 1;
            for (i = 0; i < len; i++)
                if (spool[off + i] != s[i]) same = 0;
            if (same) return off;
        }
        off += s_len(&spool[off]) + 1;
    }
    if (spoolused + len + 1 >= SPOOLSZ) {
        seterr("string pool full");
        return 0;
    }
    off = spoolused;
    for (i = 0; i < len; i++) spool[off + i] = s[i];
    spool[off + len] = 0;
    spoolused += len + 1;
    return off;
}
void push_str(char *s)
{
    push_val(V_STR, spool_add(s, s_len(s)), 0);
}
int new_array(int kind)
{
    int i;
    if (narr >= MAXARR) {
        seterr("too many arrays");
        return 0;
    }
    i = narr;
    narr++;
    alen[i] = 0;
    akind[i] = kind;
    atype[i] = -1;
    return i;
}
void arr_push(int arr, int t, int a, int b)
{
    if (alen[arr] >= MAXELEM) {
        seterr("array too large");
        return;
    }
    aet[arr][alen[arr]] = t;
    aea[arr][alen[arr]] = a;
    aeb[arr][alen[arr]] = b;
    alen[arr]++;
}
int truthy(int t, int a, int b)
{
    (void)b;
    if (t == V_BOOL || t == V_INT) return a != 0;
    if (t == V_NOTHING) return 0;
    return 1;
}
int to_int(int t, int a, int b)
{
    (void)b;
    if (t == V_INT || t == V_BOOL) return a;
    if (t == V_STR && spool[a])
        return spool[a] & 255;
    seterr("expected Int");
    return 0;
}
int find_struct(int nameid)
{
    int i;
    for (i = 0; i < nstruct; i++)
        if (stname[i] == nameid) return i;
    return -1;
}
char *type_name_of(int t, int a, int b)
{
    (void)b;
    if (t == V_INT) return "Int64";
    if (t == V_BOOL) return "Bool";
    if (t == V_STR) return "String";
    if (t == V_ARR) return "Array";
    if (t == V_TUPLE) return "Tuple";
    if (t == V_DICT) return "Dict";
    if (t == V_RANGE) return "UnitRange";
    if (t == V_SYM) return "Symbol";
    if (t == V_FUNC) return "Function";
    if (t == V_STRUCT && atype[a] >= 0)
        return name_str(stname[atype[a]]);
    return "Nothing";
}
int type_id_of(int t, int a, int b)
{
    (void)b;
    if (t == V_STRUCT) return TY_STRUCT0 + atype[a];
    return t;
}
int type_id_by_name(int nameid)
{
    char *s;
    int i;
    s = name_str(nameid);
    if (s_eq(s, "Any")) return TY_ANY;
    if (s_eq(s, "Int") || s_eq(s, "Int64") ||
        s_eq(s, "Int32") || s_eq(s, "Int16") ||
        s_eq(s, "UInt") || s_eq(s, "UInt64") ||
        s_eq(s, "Float64") || s_eq(s, "Float32") ||
        s_eq(s, "Float16"))
        return V_INT;
    if (s_eq(s, "Bool")) return V_BOOL;
    if (s_eq(s, "String") || s_eq(s, "Char"))
        return V_STR;
    if (s_eq(s, "Array") || s_eq(s, "Vector") ||
        s_eq(s, "Matrix"))
        return V_ARR;
    if (s_eq(s, "Tuple")) return V_TUPLE;
    if (s_eq(s, "Dict")) return V_DICT;
    if (s_eq(s, "Symbol")) return V_SYM;
    if (s_eq(s, "Nothing")) return V_NOTHING;
    if (s_eq(s, "Integer") || s_eq(s, "Signed") ||
        s_eq(s, "Unsigned"))
        return TY_INTEGER;
    if (s_eq(s, "Number") || s_eq(s, "Real") ||
        s_eq(s, "AbstractFloat"))
        return TY_NUMBER;
    if (s_eq(s, "AbstractString")) return TY_ABSSTR;
    if (s_eq(s, "AbstractArray") ||
        s_eq(s, "AbstractVector"))
        return TY_ABSARR;
    if (s_eq(s, "Function")) return TY_FUNCTION;
    if (s_eq(s, "UnitRange") ||
        s_eq(s, "StepRange") ||
        s_eq(s, "AbstractRange"))
        return V_RANGE;
    i = find_struct(nameid);
    if (i >= 0) return TY_STRUCT0 + i;
    return TY_ANY;
}
int find_var(int nameid)
{
    int i;
    for (i = nvar - 1; i >= 0; i--)
        if (varname[i] == nameid) return i;
    return -1;
}
void bind_var(int nameid, int t, int a, int b)
{
    int i;
    for (i = nvar - 1; i >= 0; i--) {
        if (varlevel[i] < curlevel) break;
        if (varname[i] == nameid) {
            vart[i] = t;
            vara[i] = a;
            varb[i] = b;
            return;
        }
    }
    if (nvar >= MAXVAR) {
        seterr("too many variables");
        return;
    }
    varname[nvar] = nameid;
    vart[nvar] = t;
    vara[nvar] = a;
    varb[nvar] = b;
    varlevel[nvar] = curlevel;
    nvar++;
}
void set_var(int nameid, int t, int a, int b)
{
    int i;
    if (assignmode == 1 || assignmode == 3) {
        bind_var(nameid, t, a, b);
        return;
    }
    if (assignmode == 2) {
        for (i = 0; i < nvar; i++) {
            if (varlevel[i] == 0 &&
                varname[i] == nameid) {
                vart[i] = t;
                vara[i] = a;
                varb[i] = b;
                return;
            }
        }
        if (nvar >= MAXVAR) {
            seterr("too many variables");
            return;
        }
        /* insert at global level: append with
           level 0 (find_var scans from top, but
           a same-name local would shadow it;
           acceptable documented simplification) */
        varname[nvar] = nameid;
        vart[nvar] = t;
        vara[nvar] = a;
        varb[nvar] = b;
        varlevel[nvar] = 0;
        nvar++;
        return;
    }
    i = find_var(nameid);
    if (i >= 0) {
        vart[i] = t;
        vara[i] = a;
        varb[i] = b;
    } else {
        bind_var(nameid, t, a, b);
    }
}
void push_scope(void) { curlevel++; }
void pop_scope(void)
{
    while (nvar > 0 && varlevel[nvar - 1] >= curlevel &&
           curlevel > 0)
        nvar--;
    if (curlevel > 0) curlevel--;
}
