/* toz13.c - Tiny Oz builtins 2: ports,
 * cells, type tests (overlay). */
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
int bad_arity(int p);
int type_err(int p);
int arg_int(int p, int v, int *out);
int builtin_call_a(int p, int id, int *args,
                   int arity, int *out);
int builtin_call(int p, int id, int *args,
                 int arity, int *out)
{
    int d, r, a, b;
    r = builtin_call_a(p, id, args, arity, out);
    if (r != 99) return r;
    *out = mkunit();
    if (id == B_NEWPORT) {
        int tail, port;
        if (arity != 1 && arity != 2)
            return bad_arity(p);
        tail = mkvar();
        rpush(tail);
        port = val_alloc(V_PORT, tail, 0);
        rpop();
        if (arity == 2) {
            if (!unify(args[0], tail) ||
                !unify(args[1], port)) {
                raise_exc(p, mkatom(atom_failure));
                return -1;
            }
            return 1;
        }
        if (!unify(args[0], tail)) {
            raise_exc(p, mkatom(atom_failure));
            return -1;
        }
        *out = port;
        return 1;
    }
    if (id == B_SEND) {
        int tail, msg;
        if (arity != 2) return bad_arity(p);
        d = deref(args[0]);
        if (vtype[d] == V_VAR) return 0;
        if (vtype[d] != V_PORT) return type_err(p);
        tail = mkvar();
        rpush(tail);
        msg = mkcons(args[1], tail);
        rpop();
        if (!unify(vx[d], msg)) {
            raise_exc(p, mkatom(atom_failure));
            return -1;
        }
        vx[d] = tail;
        return 1;
    }
    if (id == B_CLOSEPORT) {
        if (arity != 1) return bad_arity(p);
        d = deref(args[0]);
        if (vtype[d] == V_VAR) return 0;
        if (vtype[d] != V_PORT) return type_err(p);
        if (!unify(vx[d], mknil())) {
            raise_exc(p, mkatom(atom_failure));
            return -1;
        }
        return 1;
    }
    if (id == B_NEWCELL) {
        int cell;
        if (arity != 1 && arity != 2)
            return bad_arity(p);
        rpush(args[0]);
        cell = val_alloc(V_CELL, args[0], 0);
        rpop();
        if (arity == 2) {
            if (!unify(args[1], cell)) {
                raise_exc(p, mkatom(atom_failure));
                return -1;
            }
            return 1;
        }
        *out = cell;
        return 1;
    }
    if (id == B_ACCESS) {
        if (arity != 1 && arity != 2)
            return bad_arity(p);
        d = deref(args[0]);
        if (vtype[d] == V_VAR) return 0;
        if (vtype[d] != V_CELL) return type_err(p);
        if (arity == 2) {
            if (!unify(args[1], vx[d])) {
                raise_exc(p, mkatom(atom_failure));
                return -1;
            }
            return 1;
        }
        *out = vx[d];
        return 1;
    }
    if (id == B_ASSIGN) {
        if (arity != 2) return bad_arity(p);
        d = deref(args[0]);
        if (vtype[d] == V_VAR) return 0;
        if (vtype[d] != V_CELL) return type_err(p);
        vx[d] = args[1];
        return 1;
    }
    if (id == B_ABS || id == B_MIN ||
        id == B_MAX) {
        if (id == B_ABS) {
            if (arity != 1) return bad_arity(p);
            r = arg_int(p, args[0], &a);
            if (r <= 0) return r;
            *out = mkint(a < 0 ? -a : a);
            return 1;
        }
        if (arity != 2) return bad_arity(p);
        r = arg_int(p, args[0], &a);
        if (r <= 0) return r;
        r = arg_int(p, args[1], &b);
        if (r <= 0) return r;
        if (id == B_MIN) *out = mkint(a < b ? a : b);
        else *out = mkint(a > b ? a : b);
        return 1;
    }
    if (id >= B_ISINT && id <= B_ISBOOL) {
        if (arity != 1) return bad_arity(p);
        d = deref(args[0]);
        if (vtype[d] == V_VAR) return 0;
        r = 0;
        if (id == B_ISINT) r = vtype[d] == V_INT;
        else if (id == B_ISATOM)
            r = vtype[d] == V_ATOM;
        else if (id == B_ISLIST)
            r = vtype[d] == V_CONS ||
                vtype[d] == V_NIL;
        else if (id == B_ISREC)
            r = vtype[d] == V_REC;
        else if (id == B_ISCELL)
            r = vtype[d] == V_CELL;
        else if (id == B_ISPORT)
            r = vtype[d] == V_PORT;
        else if (id == B_ISFUN)
            r = vtype[d] == V_FUN ||
                vtype[d] == V_BUILTIN;
        else if (id == B_ISBOOL)
            r = vtype[d] == V_ATOM &&
                (vx[d] == atom_true ||
                 vx[d] == atom_false);
        *out = mkbool(r);
        return 1;
    }
    if (id == B_LABEL) {
        if (arity != 1) return bad_arity(p);
        d = deref(args[0]);
        if (vtype[d] == V_VAR) return 0;
        if (vtype[d] == V_REC)
            *out = mkatom(vy[d]);
        else if (vtype[d] == V_CONS)
            *out = mkatom(intern_atom("|", 1));
        else if (vtype[d] == V_NIL)
            *out = mkatom(atom_nil);
        else if (vtype[d] == V_ATOM ||
                 vtype[d] == V_INT)
            *out = d;
        else return type_err(p);
        return 1;
    }
    if (id == B_ARITY) {
        int f, acc;
        if (arity != 1) return bad_arity(p);
        d = deref(args[0]);
        if (vtype[d] == V_VAR) return 0;
        if (vtype[d] == V_CONS) {
            *out = mkcons(mkint(1),
                          mkcons(mkint(2), mknil()));
            return 1;
        }
        if (vtype[d] != V_REC) {
            *out = mknil();
            return 1;
        }
        acc = mknil();
        f = vx[d];
        rpush(acc);
        while (vtype[f] == V_CONS) {
            acc = mkcons(vx[vx[f]], acc);
            rootstk_update(acc);
            f = vy[f];
        }
        rpop();
        /* reverse acc */
        {
            int rev, t;
            rev = mknil();
            t = acc;
            rpush(rev);
            while (vtype[t] == V_CONS) {
                rev = mkcons(vx[t], rev);
                rootstk_update(rev);
                t = vy[t];
            }
            rpop();
            *out = rev;
        }
        return 1;
    }
    return type_err(p);
}
