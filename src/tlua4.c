/* tlua4.c - Tiny Lua builtins and libraries */
#include "tlua.h"
#define B_PRINT 1
#define B_TYPE 2
#define B_TOSTRING 3
#define B_TONUMBER 4
#define B_PAIRS 5
#define B_IPAIRS 6
#define B_NEXT 7
#define B_IPAIRSITER 8
#define B_SELECT 9
#define B_ERROR 10
#define B_ASSERT 11
#define B_PCALL 12
#define B_RAWGET 13
#define B_RAWSET 14
#define B_RAWEQUAL 15
#define B_LOADSTRING 16
#define B_STR_LEN 101
#define B_STR_SUB 102
#define B_STR_UPPER 103
#define B_STR_LOWER 104
#define B_STR_REP 105
#define B_STR_REVERSE 106
#define B_STR_BYTE 107
#define B_STR_CHAR 108
#define B_STR_FORMAT 109
#define B_STR_FIND 110
#define B_STR_GSUB 111
#define B_MATH_ABS 121
#define B_MATH_MAX 122
#define B_MATH_MIN 123
#define B_MATH_FLOOR 124
#define B_MATH_CEIL 125
#define B_MATH_SQRT 126
#define B_MATH_RANDOM 127
#define B_MATH_RANDOMSEED 128
#define B_MATH_FMOD 129
#define B_MATH_POW 130
#define B_TAB_INSERT 141
#define B_TAB_REMOVE 142
#define B_TAB_CONCAT 143
#define B_TAB_SORT 144
#define B_TAB_PACK 145
#define B_TAB_UNPACK 146
#define B_OS_EXIT 161
#define B_IO_WRITE 171
#define B_IO_READ 172


Val *builtin_call(int code, Val *args, int nargs)
{
    char buf[128];
    int i;
    int j;
    int n;
    if (code == B_PRINT)
        return tl_do_print(args, nargs, 1);
    if (code == B_IO_WRITE)
        return tl_do_print(args, nargs, 0);
    if (code == B_TYPE) {
        if (nargs < 1)
            return tl_ret1(tl_mkstr("nil"));
        return tl_ret1(tl_mkstr(type_name(args[0].t)));
    }
    if (code == B_TOSTRING) {
        if (nargs < 1)
            return tl_ret1(tl_mkstr("nil"));
        if (args[0].t == T_STR)
            return tl_ret1(&args[0]);
        val_str(&args[0], buf, 128);
        return tl_ret1(tl_mkstr(buf));
    }
    if (code == B_TONUMBER) {
        int ok;
        if (nargs < 1)
            return tl_ret1(mknil());
        if (args[0].t == T_INT)
            return tl_ret1(&args[0]);
        if (args[0].t != T_STR)
            return tl_ret1(mknil());
        if (nargs >= 2) {
            int base;
            int v;
            int any;
            base = tl_arg_int(args, nargs, 1, 10);
            v = 0;
            any = 0;
            for (i = 0; args[0].s[i]; i++) {
                int c;
                int d;
                c = args[0].s[i] & 255;
                if (c >= '0' && c <= '9') d = c - '0';
                else if (c >= 'a' && c <= 'z') d = c - 'a' + 10;
                else if (c >= 'A' && c <= 'Z') d = c - 'A' + 10;
                else if (c == ' ' && !any) continue;
                else break;
                if (d >= base)
                    break;
                v = v * base + d;
                any = 1;
            }
            if (!any || args[0].s[i])
                return tl_ret1(mknil());
            return tl_ret1(mkint(v));
        }
        n = parse_num_str(args[0].s, &ok);
        if (!ok)
            return tl_ret1(mknil());
        return tl_ret1(mkint(n));
    }
    if (code == B_PAIRS || code == B_IPAIRS) {
        if (nargs < 1 || args[0].t != T_TABLE) {
            seterr("pairs/ipairs expects a table");
            return tl_ret1(mknil());
        }
        mn = 3;
        mvals[0].t = T_BUILTIN;
        mvals[0].n = code == B_PAIRS ? B_NEXT : B_IPAIRSITER;
        mvals[0].s = "";
        mvals[1] = args[0];
        if (code == B_PAIRS)
            mvals[2] = *mknil();
        else
            mvals[2] = *mkint(0);
        return mk(mvals[0].t, mvals[0].n, mvals[0].s);
    }
    if (code == B_NEXT) {
        int ti;
        if (nargs < 1 || args[0].t != T_TABLE) {
            seterr("next expects a table");
            return tl_ret1(mknil());
        }
        ti = args[0].n;
        i = 0;
        if (nargs >= 2 && args[1].t != T_NIL) {
            i = table_find(ti, &args[1]);
            if (i < 0) {
                seterr("invalid key to next");
                return tl_ret1(mknil());
            }
            i++;
        }
        if (i >= tlen[ti])
            return tl_ret1(mknil());
        mn = 2;
        mvals[0] = tkeys[ti][i];
        mvals[1] = tvals[ti][i];
        return mk(mvals[0].t, mvals[0].n, mvals[0].s);
    }
    if (code == B_IPAIRSITER) {
        Val k;
        Val v;
        if (nargs < 1 || args[0].t != T_TABLE)
            return tl_ret1(mknil());
        i = tl_arg_int(args, nargs, 1, 0) + 1;
        k.t = T_INT;
        k.n = i;
        k.s = "";
        v = *table_get(&args[0], &k);
        if (v.t == T_NIL)
            return tl_ret1(mknil());
        mn = 2;
        mvals[0] = k;
        mvals[1] = v;
        return mkint(i);
    }
    if (code == B_SELECT) {
        if (nargs >= 1 && args[0].t == T_STR &&
            s_eq(args[0].s, "#"))
            return tl_ret1(mkint(nargs - 1));
        i = tl_arg_int(args, nargs, 0, 1);
        if (i < 0)
            i = nargs + i;
        mn = 0;
        for (j = i; j < nargs && mn < MAXARGS; j++) {
            mvals[mn] = args[j];
            mn++;
        }
        if (mn > 0)
            return mk(mvals[0].t, mvals[0].n, mvals[0].s);
        return mknil();
    }
    if (code >= 101 && code != 161 &&
        code != 171 && code != 172)
        return tl_lib_builtin(code, args, nargs);
    return tl_core2_builtin(code, args, nargs);
}
