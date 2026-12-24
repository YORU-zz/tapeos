/* cpp01.c - CPP (split out of CC 2026-12-17; was cc05.c): skip_ws, read_id, expand_into, expand_text */
#include "cpp.h"

/* defined in other TUs (or below) */
int pool_eq(int off, char *s);
void pool_copy_lim(int off, char *dst, int lim);
int is_alpha(int c);
int is_alnum(int c);
int find_macro(char *name);

int skip_ws(char *s, int i)
{
    while (s[i] == 32 || s[i] == 9)
        i++;
    return i;
}

int read_id(char *s, int i, char *dst)
{
    int j;
    j = 0;
    while (is_alnum(s[i] & 255)) {
        if (j < 63)
            dst[j++] = s[i];
        i++;
    }
    dst[j] = 0;
    return i;
}

void expand_into(char *out, int *outlen, char *s, int depth)
{
    /* All locals at function top level: nested
       block arrays (body/subst/pid) miscompiled
       under CC itself and function-like macro
       arguments were not substituted on the
       machine (host build was right). */
    int i;
    int j;
    int m;
    int q;
    int nargs;
    int paren;
    int k;
    int bi;
    int si;
    int p;
    int a;
    int e;
    int done;
    char id[64];
    char pid[64];
    /* Frame diet (2026-12-25): body/subst were
       512/768, a 1.4 KB frame; two nested
       expand_into frames plus the preprocess
       chain overran the 0xC600 own-stack room
       below the CPP image end (macro use hung
       or rebooted on-machine, found by the
       stage-5 CPP/TPYTHON xmil proof).  Macro
       bodies over 255 bytes and substitutions
       over 383 bytes are truncated. */
    char body[256];
    char subst[384];
    i = 0;
    while (s[i]) {
        if (s[i] == 34 || s[i] == 39) {
            q = s[i];
            out[(*outlen)++] = s[i++];
            while (s[i] && s[i] != q) {
                if (s[i] == 92 && s[i + 1])
                    out[(*outlen)++] = s[i++];
                out[(*outlen)++] = s[i++];
            }
            if (s[i])
                out[(*outlen)++] = s[i++];
            continue;
        }
        if (is_alpha(s[i] & 255)) {
            i = read_id(s, i, id);
            m = find_macro(id);
            if (m >= 0 && depth < 8) {
                if (macro_nparam[m] < 0) {
                    pool_copy_lim(macro_body[m], body, 255);
                    expand_into(out, outlen, body, depth + 1);
                    continue;
                }
                j = skip_ws(s, i);
                if (s[j] == '(') {
                    nargs = 0;
                    j++;
                    paren = 1;
                    k = 0;
                    arg_buf[0][0] = 0;
                    while (s[j] && paren > 0) {
                        if (s[j] == '(')
                            paren++;
                        if (s[j] == ')') {
                            paren--;
                            if (paren == 0) {
                                j++;
                                break;
                            }
                        }
                        if (s[j] == ',' && paren == 1) {
                            arg_buf[nargs][k] = 0;
                            nargs++;
                            if (nargs > 3)
                                nargs = 3;
                            k = 0;
                            j++;
                            continue;
                        }
                        if (k < 255)
                            arg_buf[nargs][k++] = s[j];
                        j++;
                    }
                    arg_buf[nargs][k] = 0;
                    nargs++;
                    i = j;
                    {
                        pool_copy_lim(macro_body[m], body, 255);
                        bi = 0;
                        si = 0;
                        while (body[bi]) {
                            if (body[bi] == '#' && body[bi + 1] == '#') {
                                bi += 2;
                                bi = skip_ws(body, bi);
                                while (si > 0 &&
                                    (subst[si - 1] == 32 ||
                                    subst[si - 1] == 9))
                                    si--;
                                continue;
                            }
                            if (body[bi] == '#') {
                                bi++;
                                bi = skip_ws(body, bi);
                                bi = read_id(body, bi, pid);
                                if (si < 383) subst[si++] = 34;
                                p = 0;
                                while (p < macro_nparam[m]) {
                                    if (pool_eq(macro_param[m * 4 + p], pid)) {
                                        a = skip_ws(arg_buf[p], 0);
                                        while (arg_buf[p][a]) {
                                            if (si < 383) subst[si++] = arg_buf[p][a];
                                            a++;
                                        }
                                    }
                                    p++;
                                }
                                if (si < 383) subst[si++] = 34;
                                continue;
                            }
                            if (is_alpha(body[bi] & 255)) {
                                bi = read_id(body, bi, pid);
                                done = 0;
                                p = 0;
                                while (p < macro_nparam[m]) {
                                    if (pool_eq(macro_param[m * 4 + p], pid)) {
                                        a = skip_ws(arg_buf[p], 0);
                                        e = a;
                                        while (arg_buf[p][e])
                                            e++;
                                        while (e > a &&
                                            (arg_buf[p][e - 1] == 32 ||
                                            arg_buf[p][e - 1] == 9))
                                            e--;
                                        while (a < e) {
                                            if (si < 383) subst[si++] = arg_buf[p][a];
                                            a++;
                                        }
                                        done = 1;
                                    }
                                    p++;
                                }
                                if (!done) {
                                    a = 0;
                                    while (pid[a]) {
                                        if (si < 383) subst[si++] = pid[a];
                                        a++;
                                    }
                                }
                                continue;
                            }
                            if (si < 383) subst[si++] = body[bi]; bi++;
                        }
                        subst[si] = 0;
                        expand_into(out, outlen, subst, depth + 1);
                    }
                    continue;
                }
            }
            j = 0;
            while (id[j])
                out[(*outlen)++] = id[j++];
            continue;
        }
        out[(*outlen)++] = s[i++];
    }
    out[*outlen] = 0;
}

void expand_text(char *s, int depth)
{
    int len;
    len = 0;
    expand_into(exp_buf, &len, s, depth);
}

