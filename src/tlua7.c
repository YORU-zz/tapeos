/* tlua7.c - Tiny Lua string/math/table
 * libraries and builtin registration */
#include "tlua.h"
#define B_PRINT 1
#define B_TYPE 2
#define B_TOSTRING 3
#define B_TONUMBER 4
#define B_PAIRS 5
#define B_IPAIRS 6
#define B_NEXT 7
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

Val *tl_lib_builtin(int code, Val *args, int nargs)
{
    char buf[128];
    char buf2[128];
    int i;
    int j;
    int n;
    /* string library */
    if (code >= 101 && code <= 111) {
        tl_arg_str(args, nargs, 0, buf, 128);
        n = s_len(buf);
        if (code == B_STR_LEN)
            return tl_ret1(mkint(n));
        if (code == B_STR_SUB) {
            int a;
            int b;
            a = tl_norm_index(tl_arg_int(args, nargs, 1, 1), n, 1);
            b = tl_norm_index(tl_arg_int(args, nargs, 2, -1), n, n);
            if (a < 1) a = 1;
            if (b > n) b = n;
            j = 0;
            for (i = a; i <= b; i++) {
                buf2[j] = buf[i-1];
                j++;
            }
            buf2[j] = 0;
            return tl_ret1(tl_mkstr(buf2));
        }
        if (code == B_STR_UPPER || code == B_STR_LOWER) {
            for (i = 0; buf[i]; i++) {
                if (code == B_STR_UPPER &&
                    buf[i] >= 'a' && buf[i] <= 'z')
                    buf[i] = buf[i] - 32;
                if (code == B_STR_LOWER &&
                    buf[i] >= 'A' && buf[i] <= 'Z')
                    buf[i] = buf[i] + 32;
            }
            return tl_ret1(tl_mkstr(buf));
        }
        if (code == B_STR_REP) {
            char out[256];
            int cnt;
            cnt = tl_arg_int(args, nargs, 1, 0);
            j = 0;
            while (cnt > 0) {
                for (i = 0; buf[i] && j < 250; i++) {
                    out[j] = buf[i];
                    j++;
                }
                cnt--;
            }
            out[j] = 0;
            return tl_ret1(tl_mkstr(out));
        }
        if (code == B_STR_REVERSE) {
            for (i = 0; i < n; i++)
                buf2[i] = buf[n-1-i];
            buf2[n] = 0;
            return tl_ret1(tl_mkstr(buf2));
        }
        if (code == B_STR_BYTE) {
            i = tl_norm_index(tl_arg_int(args, nargs, 1, 1), n, 1);
            if (i < 1 || i > n)
                return tl_ret1(mknil());
            return tl_ret1(mkint(buf[i-1] & 255));
        }
        if (code == B_STR_CHAR) {
            for (i = 0; i < nargs && i < 100; i++)
                buf[i] = tl_arg_int(args, nargs, i, 0);
            buf[i] = 0;
            return tl_ret1(tl_mkstr(buf));
        }
        if (code == B_STR_FORMAT)
            return tl_str_format(args, nargs);
        if (code == B_STR_FIND) {
            int start;
            tl_arg_str(args, nargs, 1, buf2, 128);
            start = tl_norm_index(tl_arg_int(args, nargs, 2, 1), n, 1);
            if (start < 1) start = 1;
            i = tl_find_sub(buf, buf2, start);
            if (i < 0)
                return tl_ret1(mknil());
            mn = 2;
            mvals[0] = *mkint(i);
            mvals[1] = *mkint(i + s_len(buf2) - 1);
            return mkint(i);
        }
        if (code == B_STR_GSUB) {
            char pat[96];
            char rep[96];
            char out[256];
            int cnt;
            int lp;
            tl_arg_str(args, nargs, 1, pat, 96);
            tl_arg_str(args, nargs, 2, rep, 96);
            lp = s_len(pat);
            cnt = 0;
            i = 1;
            j = 0;
            if (lp == 0)
                return tl_ret1(tl_mkstr(buf));
            while (buf[i-1] && j < 240) {
                int at;
                at = tl_find_sub(buf, pat, i);
                if (at < 0) {
                    while (buf[i-1] && j < 250) {
                        out[j] = buf[i-1];
                        j++;
                        i++;
                    }
                    break;
                }
                while (i < at && j < 250) {
                    out[j] = buf[i-1];
                    j++;
                    i++;
                }
                {
                    int k;
                    for (k = 0; rep[k] && j < 250; k++) {
                        out[j] = rep[k];
                        j++;
                    }
                }
                i = at + lp;
                cnt++;
            }
            out[j] = 0;
            mn = 2;
            mvals[0] = *tl_mkstr(out);
            mvals[1] = *mkint(cnt);
            return mk(mvals[0].t, mvals[0].n, mvals[0].s);
        }
    }
    /* math library (integer) */
    if (code >= 121 && code <= 130) {
        int a;
        int b;
        a = tl_arg_int(args, nargs, 0, 0);
        b = tl_arg_int(args, nargs, 1, 0);
        if (code == B_MATH_ABS)
            return tl_ret1(mkint(a < 0 ? -a : a));
        if (code == B_MATH_MAX) {
            n = a;
            for (i = 1; i < nargs; i++) {
                j = tl_arg_int(args, nargs, i, 0);
                if (j > n) n = j;
            }
            return tl_ret1(mkint(n));
        }
        if (code == B_MATH_MIN) {
            n = a;
            for (i = 1; i < nargs; i++) {
                j = tl_arg_int(args, nargs, i, 0);
                if (j < n) n = j;
            }
            return tl_ret1(mkint(n));
        }
        if (code == B_MATH_FLOOR || code == B_MATH_CEIL)
            return tl_ret1(mkint(a));
        if (code == B_MATH_SQRT) {
            n = 0;
            while ((n + 1) * (n + 1) <= a)
                n++;
            return tl_ret1(mkint(n));
        }
        if (code == B_MATH_RANDOMSEED) {
            rndseed = a & 32767;
            if (rndseed == 0)
                rndseed = 1;
            mn = 0;
            return mknil();
        }
        if (code == B_MATH_RANDOM) {
            rndseed = (rndseed * 25173 + 13849) & 32767;
            if (nargs == 0)
                return tl_ret1(mkint(rndseed));
            if (nargs == 1) {
                if (a <= 0)
                    return tl_ret1(mkint(1));
                return tl_ret1(mkint(rndseed % a + 1));
            }
            if (b < a)
                return tl_ret1(mkint(a));
            return tl_ret1(mkint(a + rndseed % (b - a + 1)));
        }
        if (code == B_MATH_FMOD) {
            if (b == 0)
                seterr("division by zero");
            return tl_ret1(mkint(b == 0 ? 0 : a % b));
        }
        if (code == B_MATH_POW) {
            n = 1;
            if (b < 0)
                return tl_ret1(mkint(0));
            for (i = 0; i < b; i++)
                n = n * a;
            return tl_ret1(mkint(n));
        }
    }
    if (code >= 141)
        return tl_table_builtin(code, args, nargs);
    seterr("unknown builtin");
    mn = 0;
    return mknil();
}
