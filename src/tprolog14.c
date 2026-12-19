/* tprolog14.c - Tiny Prolog prelude
 * and script loading. */
#include "tprolog.h"
#ifndef __CC__
#include <stdio.h>
int __cc_conout(int c)
{
    if (c == '\r')
        return c;
    putchar(c);
    fflush(stdout);
    return c;
}
int __cc_getlin(char *buf, int max)
{
    int n;
    if (!fgets(buf, max, stdin))
        return -1;
    n = 0;
    while (buf[n] && buf[n] != '\n' &&
           buf[n] != '\r')
        n++;
    buf[n] = 0;
    return n;
}
int __cc_peek(int addr) { return 0; }
int __cc_poke(int addr, int val) { return 0; }
int __cc_peek16(int addr) { return 0; }
int __cc_fs_begin(void) { return 1; }
int __cc_fs_find(void) { return 0; }
int __cc_blk_read(int drv, int rec, char *buf)
{
    return 1;
}
#endif

static char pc0[] = "append([], Ys, Ys).";
static char pc1[] = "append([X|Xs], Ys, [X|Zs]) :-     append(Xs, Ys, Zs).";
static char pc2[] = "member(X, [X|_]).";
static char pc3[] = "member(X, [_|T]) :- member(X, T).";
static char pc4[] = "select(X, [X|T], T).";
static char pc5[] = "select(X, [Y|T], [Y|R]) :-     select(X, T, R).";
static char pc6[] = "reverse(Xs, Ys) :- rev_acc(Xs, [], Ys).";
static char pc7[] = "rev_acc([], Acc, Acc).";
static char pc8[] = "rev_acc([X|Xs], Acc, Ys) :-     rev_acc(Xs, [X|Acc], Ys).";
static char pc9[] = "permutation([], []).";
static char pc10[] = "permutation([X|Xs], Ys) :-     permutation(Xs, Zs),     select(X, Ys, Zs).";
static char pc11[] = "last([X], X).";
static char pc12[] = "last([_|T], X) :- last(T, X).";
static char pc13[] = "nth0(0, [H|_], H).";
static char pc14[] = "nth0(N, [_|T], E) :-     nth0(N1, T, E), succ(N1, N).";
static char pc15[] = "nth1(N, L, E) :-     nth0(N0, L, E), succ(N0, N).";
static char pc16[] = "sum_list([], 0).";
static char pc17[] = "sum_list([X|Xs], S) :-     sum_list(Xs, S1), S is X + S1.";
static char pc18[] = "max_list([X], X).";
static char pc19[] = "max_list([X|Xs], M) :-     max_list(Xs, M1), M is max(X, M1).";
static char pc20[] = "min_list([X], X).";
static char pc21[] = "min_list([X|Xs], M) :-     min_list(Xs, M1), M is min(X, M1).";
static char pc22[] = "list_to_set([], []).";
static char pc23[] = "list_to_set([X|Xs], Ys) :-     member(X, Xs), !, list_to_set(Xs, Ys).";
static char pc24[] = "list_to_set([X|Xs], [X|Ys]) :-     list_to_set(Xs, Ys).";
static char pc25[] = "include(_, [], []).";
static char pc26[] = "include(P, [H|T], [H|R]) :-     call(P, H), !, include(P, T, R).";
static char pc27[] = "include(P, [_|T], R) :- include(P, T, R).";
static char pc28[] = "exclude(_, [], []).";
static char pc29[] = "exclude(P, [H|T], R) :-     call(P, H), !, exclude(P, T, R).";
static char pc30[] = "exclude(P, [H|T], [H|R]) :-     exclude(P, T, R).";
static char pc31[] = "foldl(_, [], Acc, Acc).";
static char pc32[] = "foldl(P, [H|T], Acc, R) :-     call(P, H, Acc, Acc1),     foldl(P, T, Acc1, R).";
static char pc33[] = "numlist(Lo, Hi, []) :- Lo > Hi, !.";
static char pc34[] = "numlist(Lo, Hi, [Lo|T]) :-     Lo1 is Lo + 1, numlist(Lo1, Hi, T).";


void load_prelude(void)
{
    int saved_h;
    int saved_v;
    saved_h = heap_top;
    saved_v = var_top;
    run_text(pc0, 0);
    run_text(pc1, 0);
    run_text(pc2, 0);
    run_text(pc3, 0);
    run_text(pc4, 0);
    run_text(pc5, 0);
    run_text(pc6, 0);
    run_text(pc7, 0);
    run_text(pc8, 0);
    run_text(pc9, 0);
    run_text(pc10, 0);
    run_text(pc11, 0);
    run_text(pc12, 0);
    run_text(pc13, 0);
    run_text(pc14, 0);
    run_text(pc15, 0);
    run_text(pc16, 0);
    run_text(pc17, 0);
    run_text(pc18, 0);
    run_text(pc19, 0);
    run_text(pc20, 0);
    run_text(pc21, 0);
    run_text(pc22, 0);
    run_text(pc23, 0);
    run_text(pc24, 0);
    run_text(pc25, 0);
    run_text(pc26, 0);
    run_text(pc27, 0);
    run_text(pc28, 0);
    run_text(pc29, 0);
    run_text(pc30, 0);
    run_text(pc31, 0);
    run_text(pc32, 0);
    run_text(pc33, 0);
    run_text(pc34, 0);
    heap_top = saved_h;
    var_top = saved_v;
    errflag = 0;
}

#ifdef __CC__
#define K_NAMEBUF 0xE358
#define K_CURDRV 0xE904
static int upcase(int c)
{
    return (c >= 'a' && c <= 'z') ? c - 32 : c;
}
static char secbuf[256];
int load_script(char *file, char *buf, int cap)
{
    char name10[10];
    int drv;
    int old;
    int ent;
    int rec;
    int left;
    int len;
    int i;
    int c;
    drv = __cc_peek(K_CURDRV) == 1 ? 1 : 0;
    if (file[0] && upcase(file[1] & 255) == 'D' &&
        file[2] >= '0' && file[2] <= '9' &&
        file[3] == ':') {
        if (upcase(file[0] & 255) == 'F' &&
            file[2] == '0')
            drv = 0;
        else if (upcase(file[0] & 255) == 'R' &&
                 file[2] == '0')
            drv = 1;
        else
            return -1;
        file += 4;
    }
    if (file[0] == '/')
        file++;
    i = 0;
    while (file[i]) {
        c = file[i] & 255;
        if (i >= 10 || c <= 32 || c == '/' ||
            c == ':')
            return -1;
        name10[i] = upcase(c);
        i++;
    }
    if (i == 0)
        return -1;
    while (i < 10)
        name10[i++] = ' ';
    old = __cc_peek(K_CURDRV);
    for (i = 0; i < 10; i++)
        __cc_poke(K_NAMEBUF + i, name10[i] & 255);
    __cc_poke(K_CURDRV, drv);
    ent = 0;
    if (__cc_fs_begin() == 0)
        ent = __cc_fs_find();
    __cc_poke(K_CURDRV, old);
    if (ent == 0)
        return -1;
    rec = __cc_peek16(ent + 10);
    left = __cc_peek16(ent + 12);
    len = 0;
    while (left > 0 && len < cap - 1) {
        int n;
        if (__cc_blk_read(drv, rec, secbuf) != 0)
            break;
        rec++;
        n = left > 256 ? 256 : left;
        if (n > cap - 1 - len)
            n = cap - 1 - len;
        for (i = 0; i < n; i++) {
            buf[len] = secbuf[i];
            len++;
        }
        left -= n;
    }
    buf[len] = 0;
    return len;
}
#else
int load_script(char *file, char *buf, int cap)
{
    FILE *f;
    int n;
    f = fopen(file, "r");
    if (!f)
        return -1;
    n = fread(buf, 1, cap - 1, f);
    fclose(f);
    buf[n] = 0;
    return n;
}
#endif

