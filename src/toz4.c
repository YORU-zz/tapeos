/* toz4.c - Tiny Oz builtins (overlay).
 * Oz-shaped: {Show X}, {NewPort S P},
 * {Send P M}, {NewCell V C}, {Access C X},
 * {Assign C V}; value-returning forms
 * {Length L}, {Map L F} etc. are also accepted
 * (documented deviation, see lang-tinyoz.md).
 * A builtin that needs a determined argument
 * suspends the calling thread instead of
 * failing: that is the dataflow contract. */
#include "toz.h"
#define B_SHOW 1
#define B_BROWSE 2
#define B_LENGTH 3
#define B_APPEND 4
#define B_MAP 5
#define B_FOLDL 6
#define B_FILTER 7
#define B_REVERSE 8
#define B_MEMBER 9
#define B_NTH 10
#define B_ISDET 11
#define B_WAIT 12
#define B_DELAY 13
#define B_NEWPORT 14
#define B_SEND 15
#define B_NEWCELL 16
#define B_ACCESS 17
#define B_ASSIGN 18
#define B_ABS 19
#define B_MIN 20
#define B_MAX 21
#define B_ISINT 22
#define B_ISATOM 23
#define B_ISLIST 24
#define B_ISREC 25
#define B_ISCELL 26
#define B_ISPORT 27
#define B_ISFUN 28
#define B_ISBOOL 29
#define B_QUIT 30
#define B_HEAD 31
#define B_TAIL 32
#define B_LABEL 33
#define B_ARITY 34
#define B_CLOSEPORT 35

int str_to_list(char *s)
{
    int i, v;
    v = mknil();
    rpush(v);
    for (i = s_len(s) - 1; i >= 0; i--) {
        v = mkcons(mkint(s[i] & 255), v);
        rootstk_update(v);
    }
    rpop();
    return v;
}
int bad_arity(int p)
{
    seterr("builtin arity");
    raise_exc(p, mkatom(atom_error));
    return -1;
}
int type_err(int p)
{
    raise_exc(p, mkatom(atom_error));
    return -1;
}
/* 1 determined int in *out, 0 suspend, -1 exc */
int arg_int(int p, int v, int *out)
{
    int d;
    d = deref(v);
    if (vtype[d] == V_VAR) return 0;
    if (vtype[d] != V_INT) return type_err(p);
    *out = vx[d];
    return 1;
}
/* Walk a list spine: 1 proper list, 0 suspend
 * on unbound tail, -1 not a list. */
int list_spine(int p, int v)
{
    int d;
    d = deref(v);
    while (vtype[d] == V_CONS) d = deref(vy[d]);
    if (vtype[d] == V_VAR) return 0;
    if (vtype[d] != V_NIL) return type_err(p);
    return 1;
}
int list_copy_append(int a, int b)
{
    int acc, t, r;
    acc = mknil();
    t = deref(a);
    rpush(acc);
    while (vtype[t] == V_CONS) {
        acc = mkcons(vx[t], acc);
        rootstk_update(acc);
        t = deref(vy[t]);
    }
    r = b;
    rootstk_update(acc);
    rpush(r);
    t = acc;
    while (vtype[t] == V_CONS) {
        r = mkcons(vx[t], r);
        rootstk_update(r);
        t = vy[t];
    }
    rpop(); rpop();
    return r;
}
int builtin_call_a(int p, int id, int *args,
                 int arity, int *out)
{
    int d, r, a, b;
    *out = mkunit();
    if (id == B_SHOW || id == B_BROWSE) {
        if (arity != 1) return bad_arity(p);
        if (id == B_SHOW) print_show(args[0]);
        else print_val(args[0], 0);
        out_s("\r\n");
        return 1;
    }
    if (id == B_QUIT) {
        quit_flag = 1;
        return 1;
    }
    if (id == B_ISDET) {
        if (arity != 1) return bad_arity(p);
        *out = mkbool(is_det(args[0]));
        return 1;
    }
    if (id == B_WAIT) {
        if (arity != 1) return bad_arity(p);
        if (!is_det(args[0])) return 0;
        return 1;
    }
    if (id == B_DELAY) {
        if (arity != 1) return bad_arity(p);
        r = arg_int(p, args[0], &a);
        if (r <= 0) return r;
        if (a <= 0) return 1;
        tsleep[p] = tick + a;
        tstatus[p] = TS_SLEEP;
        return 3;
    }
    if (id == B_LENGTH) {
        if (arity != 1 && arity != 2)
            return bad_arity(p);
        r = list_spine(p, args[0]);
        if (r <= 0) return r;
        a = list_len_det(args[0]);
        if (arity == 2) {
            if (!unify(args[1], mkint(a))) {
                raise_exc(p, mkatom(atom_failure));
                return -1;
            }
            return 1;
        }
        *out = mkint(a);
        return 1;
    }
    if (id == B_APPEND) {
        if (arity != 2 && arity != 3)
            return bad_arity(p);
        r = list_spine(p, args[0]);
        if (r <= 0) return r;
        d = list_copy_append(args[0], args[1]);
        if (arity == 3) {
            if (!unify(args[2], d)) {
                raise_exc(p, mkatom(atom_failure));
                return -1;
            }
            return 1;
        }
        *out = d;
        return 1;
    }
    if (id == B_REVERSE) {
        int acc, t;
        if (arity != 1 && arity != 2)
            return bad_arity(p);
        r = list_spine(p, args[0]);
        if (r <= 0) return r;
        acc = mknil();
        t = deref(args[0]);
        rpush(acc);
        while (vtype[t] == V_CONS) {
            acc = mkcons(vx[t], acc);
            rootstk_update(acc);
            t = deref(vy[t]);
        }
        rpop();
        if (arity == 2) {
            if (!unify(args[1], acc)) {
                raise_exc(p, mkatom(atom_failure));
                return -1;
            }
            return 1;
        }
        *out = acc;
        return 1;
    }
    if (id == B_MEMBER) {
        int t;
        if (arity != 2) return bad_arity(p);
        if (!is_det(args[0])) return 0;
        t = deref(args[1]);
        while (vtype[t] == V_CONS) {
            if (!is_det(vx[t])) return 0;
            if (val_eq_det(args[0], vx[t])) {
                *out = mkbool(1);
                return 1;
            }
            t = deref(vy[t]);
        }
        if (vtype[t] == V_VAR) return 0;
        if (vtype[t] != V_NIL) return type_err(p);
        *out = mkbool(0);
        return 1;
    }
    if (id == B_NTH) {
        int t;
        if (arity != 2) return bad_arity(p);
        r = arg_int(p, args[1], &a);
        if (r <= 0) return r;
        t = deref(args[0]);
        while (a > 1) {
            if (vtype[t] == V_VAR) return 0;
            if (vtype[t] != V_CONS)
                return type_err(p);
            t = deref(vy[t]);
            a--;
        }
        if (vtype[t] == V_VAR) return 0;
        if (vtype[t] != V_CONS) return type_err(p);
        *out = vx[t];
        return 1;
    }
    if (id == B_HEAD || id == B_TAIL) {
        if (arity != 1) return bad_arity(p);
        d = deref(args[0]);
        if (vtype[d] == V_VAR) return 0;
        if (vtype[d] != V_CONS) return type_err(p);
        *out = id == B_HEAD ? vx[d] : vy[d];
        return 1;
    }
    if (id == B_MAP || id == B_FILTER) {
        if (arity != 2) return bad_arity(p);
        return 2;
    }
    if (id == B_FOLDL) {
        if (arity != 3) return bad_arity(p);
        return 2;
    }
    return 99;
}
