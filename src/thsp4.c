/* thsp4.c - Tiny HSP built-in functions,
 * note commands and user function calls */
#include "thsp.h"
extern int sys_rettype;
extern int funcbase;

static char *builtin_names[] = {
    "rnd", "abs", "limit", "strlen", "strmid",
    "instr", "int", "str", "peek", "wpeek",
    "length", "length2", "notemax", "noteinfo",
    "gettime", "vartype", "varptr"
};
#define NBUILTIN 17
int is_builtin_func(char *name)
{
    int i;
    for (i = 0; i < NBUILTIN; i++)
        if (s_eq(builtin_names[i], name)) return 1;
    return 0;
}
static int next_rnd(void)
{
    rndseed = norm16(rndseed * 25173 + 13849);
    return rndseed & 32767;
}
int builtin_func(char *name)
{
    int n;
    int a;
    int b;
    int c;
    char s1[VALSTRSZ];
    char s2[VALSTRSZ];
    /* length/length2 take a variable name */
    if (s_eq(name, "length") ||
        s_eq(name, "length2")) {
        int vi;
        vi = -1;
        if (lex_peek_sym() == '(') {
            lex_next();
            lex_next();
            if (toktype == T_ID) vi = find_var(toktext);
            if (lex_peek_sym() == ')') lex_next();
        }
        if (vi < 0) val_push_int(0);
        else if (s_eq(name, "length"))
            val_push_int(vardim1[vi]);
        else
            val_push_int(vardim2[vi]);
        return 0;
    }
    n = parse_args(NULL, NULL, 0);
    a = 0; b = 0; c = 0;
    s1[0] = 0; s2[0] = 0;
    if (n >= 3) {
        c = val_pop_int();
        b = val_pop_int();
        val_pop_str(s1, VALSTRSZ);
        a = 0;
        /* re-derive numeric first arg when
           needed below from s1 */
        {
            int i;
            int neg;
            i = 0; neg = 0;
            if (s1[i] == '-') { neg = 1; i++; }
            while (s1[i] >= '0' && s1[i] <= '9') {
                a = a * 10 + s1[i] - '0';
                i++;
            }
            if (neg) a = -a;
        }
    } else if (n == 2) {
        /* keep both forms: pop second as int
           and string via stack inspection */
        val_to_str(nval - 1, s2, VALSTRSZ);
        b = val_pop_int();
        val_to_str(nval - 1, s1, VALSTRSZ);
        a = val_pop_int();
    } else if (n == 1) {
        val_to_str(nval - 1, s1, VALSTRSZ);
        a = val_pop_int();
    }
    if (s_eq(name, "rnd")) {
        if (a <= 0) val_push_int(0);
        else val_push_int(next_rnd() % a);
    } else if (s_eq(name, "abs")) {
        val_push_int(a < 0 ? -a : a);
    } else if (s_eq(name, "limit")) {
        if (a < b) a = b;
        if (a > c) a = c;
        val_push_int(a);
    } else if (s_eq(name, "strlen")) {
        val_push_int(s_len(s1));
    } else if (s_eq(name, "strmid")) {
        char out[VALSTRSZ];
        int i;
        int len;
        len = s_len(s1);
        if (b < 0) b = len + b;
        if (b < 0) b = 0;
        if (c < 0) c = len - b;
        i = 0;
        while (i < c && b + i < len &&
               i < VALSTRSZ - 1) {
            out[i] = s1[b + i];
            i++;
        }
        out[i] = 0;
        val_push_str(out);
    } else if (s_eq(name, "instr")) {
        int i;
        int j;
        int found;
        int start;
        start = (n >= 3) ? c : 0;
        found = -1;
        for (i = start; s1[i]; i++) {
            j = 0;
            while (s2[j] && s1[i + j] == s2[j]) j++;
            if (s2[j] == 0) { found = i; break; }
        }
        val_push_int(found);
    } else if (s_eq(name, "int")) {
        val_push_int(a);
    } else if (s_eq(name, "str")) {
        val_push_str(s1);
    } else if (s_eq(name, "peek")) {
#ifdef TH_HOST
        val_push_int(0);
#else
        val_push_int(__cc_peek(a) & 255);
#endif
    } else if (s_eq(name, "wpeek")) {
#ifdef TH_HOST
        val_push_int(0);
#else
        val_push_int(norm16(__cc_peek16(a)));
#endif
    } else if (s_eq(name, "notemax")) {
        val_push_int(note_count());
    } else if (s_eq(name, "noteinfo")) {
        /* 0: lines, 1: bytes */
        if (a == 1 && notevar >= 0)
            val_push_int(
                s_len(var_get_str(notevar, 0)));
        else
            val_push_int(note_count());
    } else if (s_eq(name, "gettime")) {
        /* no clock service: returns 0 */
        val_push_int(0);
    } else if (s_eq(name, "vartype")) {
        val_push_int(0);
    } else if (s_eq(name, "varptr")) {
        val_push_int(0);
    } else {
        val_push_int(0);
    }
    return 0;
}

/* ---- note (line buffer on a string var) ---- */
static char *note_text(void)
{
    if (notevar < 0) return "";
    if (vartype[notevar] != 1)
        var_alloc(notevar, 1, 1, 1);
    return strpool[varoff[notevar]];
}
int note_count(void)
{
    char *t;
    int i;
    int n;
    t = note_text();
    if (t[0] == 0) return 0;
    n = 1;
    for (i = 0; t[i]; i++)
        if (t[i] == '\n' && t[i + 1]) n++;
    return n;
}
static int note_line_start(char *t, int idx)
{
    int i;
    int line;
    i = 0;
    line = 0;
    while (t[i] && line < idx) {
        if (t[i] == '\n') line++;
        i++;
    }
    return i;
}
void note_get(char *buf, int cap, int idx)
{
    char *t;
    int i;
    int j;
    t = note_text();
    i = note_line_start(t, idx);
    j = 0;
    while (t[i] && t[i] != '\n' && j < cap - 1) {
        buf[j] = t[i];
        j++;
        i++;
    }
    buf[j] = 0;
}
void note_add(char *s, int idx)
{
    char *t;
    char tmp[STRSLOTSZ];
    int i;
    int pos;
    t = note_text();
    if (idx < 0 || idx >= note_count()) {
        if (t[0]) s_cat(t, "\n", STRSLOTSZ);
        s_cat(t, s, STRSLOTSZ);
        return;
    }
    pos = note_line_start(t, idx);
    tmp[0] = 0;
    for (i = 0; i < pos && i < STRSLOTSZ - 1; i++) {
        tmp[i] = t[i];
        tmp[i + 1] = 0;
    }
    s_cat(tmp, s, STRSLOTSZ);
    s_cat(tmp, "\n", STRSLOTSZ);
    s_cat(tmp, &t[pos], STRSLOTSZ);
    s_copy(t, tmp, STRSLOTSZ);
}
void note_del(int idx)
{
    char *t;
    char tmp[STRSLOTSZ];
    int i;
    int pos;
    int end;
    t = note_text();
    if (idx < 0 || idx >= note_count()) return;
    pos = note_line_start(t, idx);
    end = pos;
    while (t[end] && t[end] != '\n') end++;
    if (t[end] == '\n') end++;
    tmp[0] = 0;
    for (i = 0; i < pos && i < STRSLOTSZ - 1; i++) {
        tmp[i] = t[i];
        tmp[i + 1] = 0;
    }
    s_cat(tmp, &t[end], STRSLOTSZ);
    /* drop trailing newline left behind */
    i = s_len(tmp);
    if (i > 0 && tmp[i - 1] == '\n' &&
        note_count() <= 1)
        tmp[i - 1] = 0;
    s_copy(t, tmp, STRSLOTSZ);
}

/* ---- user function call ---- */
/* Saved local/parameter values for restore.
 * Scalar save only (documented). */
#define MAXSAVE 24
static int savevar[MAXSAVE];
static int savetype[MAXSAVE];
static int saveint[MAXSAVE];
static char savestr[MAXSAVE][STRSLOTSZ];
static int nsave;
static void save_var(int vi)
{
    if (nsave >= MAXSAVE) return;
    savevar[nsave] = vi;
    savetype[nsave] = vartype[vi];
    if (vartype[vi] == 1)
        s_copy(savestr[nsave],
               var_get_str(vi, 0), STRSLOTSZ);
    else
        saveint[nsave] = var_get_int(vi, 0);
    nsave++;
}
static void restore_vars(int mark)
{
    while (nsave > mark) {
        int vi;
        nsave--;
        vi = savevar[nsave];
        if (savetype[nsave] == 1) {
            if (vartype[vi] != 1)
                var_alloc(vi, 1, 1, 1);
            s_copy(strpool[varoff[vi]],
                   savestr[nsave], STRSLOTSZ);
        } else {
            if (vartype[vi] != 0)
                var_alloc(vi, 0, 1, 1);
            intpool[varoff[vi]] = saveint[nsave];
        }
    }
}
int call_func(int fi, int wantvalue)
{
    int isvar[MAXPARAM];
    int varidx[MAXPARAM];
    int n;
    int i;
    int mark;
    int savepos;
    int saveline;
    char *savesrc;
    int savedepth;
    int baseval;
    if (calldepth >= 24) {
        seterr("call depth");
        if (wantvalue) val_push_int(0);
        return -1;
    }
    baseval = nval;
    n = parse_args(isvar, varidx, MAXPARAM);
    /* argument values stay on the value stack
       at baseval..baseval+n-1 while parameters
       are bound below */
    mark = nsave;
    (void)baseval;
    for (i = 0; i < funcnparam[fi]; i++) {
        int vi;
        vi = get_var(funcparam[fi][i]);
        save_var(vi);
        if (funcptype[fi][i] == 3) {
            /* local: reset */
            if (vartype[vi] == 1)
                var_set_str(vi, 0, "");
            else
                var_set_int(vi, 0, 0);
        } else if (i < n) {
            if (funcptype[fi][i] == 2 &&
                isvar[i] && varidx[i] >= 0) {
                /* var param: copy in, copy back
                   after the call (below) */
                int src;
                src = varidx[i];
                if (vartype[src] == 1)
                    var_set_str(vi, 0,
                                var_get_str(src, 0));
                else
                    var_set_int(vi, 0,
                                var_get_int(src, 0));
            } else if (valtype[baseval + i] == 1) {
                var_set_str(vi, 0,
                            valstr[baseval + i]);
            } else {
                var_set_int(vi, 0,
                            valint[baseval + i]);
            }
        }
    }
    nval = baseval;
    savesrc = lexsrc;
    lex_save(&savepos, &saveline);
    savedepth = framedepth;
    lexsrc = srcbuf;
    lexpos = funcpos[fi];
    lexline = 1;
    calldepth++;
    framedepth++;
    {
        int oldbase;
        oldbase = funcbase;
        funcbase = framedepth;
        sys_rettype = 0;
        sys_stat = 0;
        sys_refstr[0] = 0;
        flow = FL_NORMAL;
        exec_block(framedepth);
        funcbase = oldbase;
    }
    calldepth--;
    framedepth = savedepth;
    if (flow == FL_RETURN || flow == FL_NORMAL)
        flow = FL_NORMAL;
    /* copy back var parameters */
    for (i = 0; i < funcnparam[fi] && i < n; i++) {
        if (funcptype[fi][i] == 2 &&
            isvar[i] && varidx[i] >= 0) {
            int vi;
            int dst;
            vi = find_var(funcparam[fi][i]);
            dst = varidx[i];
            if (vi >= 0) {
                if (vartype[vi] == 1)
                    var_set_str(dst, 0,
                                var_get_str(vi, 0));
                else
                    var_set_int(dst, 0,
                                var_get_int(vi, 0));
            }
        }
    }
    restore_vars(mark);
    lexsrc = savesrc;
    lex_restore(savepos, saveline);
    if (wantvalue) {
        if (sys_rettype == 1)
            val_push_str(sys_refstr);
        else
            val_push_int(sys_stat);
    }
    return 0;
}
