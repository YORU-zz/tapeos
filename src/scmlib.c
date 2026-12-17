/* scmlib.c - see scmlib.h.  Handles name values in
 * the Scheme global environment (a GC root), so no
 * raw Scheme pointer ever crosses to C and a live
 * handle survives collection.  All operations are
 * built as one bounded expression and evaluated
 * through the 249 sexpr/int ABI. */
#include "string.h"
#include "scheme.h"
#include "scmlib.h"

int __cc_peek16(int addr);
int __cc_scm_gate(int offset, int hl, int de, int bc);

#define SCM_MAXH 64
#define SCM_BUFSZ 512

static char scm_used[SCM_MAXH];
static char scm_buf[SCM_BUFSZ];
static char scm_tmp[128];
static char scm_expr[SCM_BUFSZ];

static int valid(scm_val v)
{
    return v >= 1 && v <= SCM_MAXH && scm_used[v - 1];
}


/* Tiny append-formatters: sprintf would pull printf
   (and stdio) into every scmlib program, pushing the
   image into the 0x9000 SCMCORE seat. */
static int app_str(char *dst, int pos, char *s)
{
    while (*s)
        dst[pos++] = *s++;
    dst[pos] = 0;
    return pos;
}

static int app_ulong(char *dst, int pos, unsigned long n)
{
    char rev[12];
    int i;
    i = 0;
    if (n == 0)
        rev[i++] = '0';
    while (n > 0) {
        rev[i++] = '0' + (int)(n % 10);
        n /= 10;
    }
    while (i > 0)
        dst[pos++] = rev[--i];
    dst[pos] = 0;
    return pos;
}

static int app_long(char *dst, int pos, long n)
{
    if (n < 0) {
        dst[pos++] = '-';
        return app_ulong(dst, pos, (unsigned long)(-n));
    }
    return app_ulong(dst, pos, (unsigned long)n);
}

static int app_int(char *dst, int pos, int n)
{
    return app_long(dst, pos, (long)n);
}

/* Store the value of expr under a fresh handle.
   expr must already be a complete expression. */
static scm_val store(char *expr)
{
    int i;
    int n;
    for (i = 0; i < SCM_MAXH; i++)
        if (!scm_used[i])
            break;
    if (i == SCM_MAXH)
        return 0;
    if (strlen(expr) > SCM_BUFSZ - 32)
        return 0;
    strcpy(scm_expr, expr);
    n = app_str(scm_buf, 0, "(define scmlibv");
    n = app_int(scm_buf, n, i + 1);
    n = app_str(scm_buf, n, " ");
    n = app_str(scm_buf, n, scm_expr);
    /* trailing 0: gate_eval converts the last value
       to int, and a define returning a list/string
       would latch E_RESULT (253) */
    n = app_str(scm_buf, n, ") 0");
    if (n < 0 || n >= SCM_BUFSZ)
        return 0;
    scmeval(scm_buf);
    if (scmerr() != 0)
        return 0;
    scm_used[i] = 1;
    return i + 1;
}

/* Evaluate "(op scmlibvN)" / "(op scmlibvN scmlibvM)"
   into a fresh handle. */
static scm_val unary(char *op, scm_val v)
{
    int n;
    if (!valid(v))
        return 0;
    n = app_str(scm_tmp, 0, "(");
    n = app_str(scm_tmp, n, op);
    n = app_str(scm_tmp, n, " scmlibv");
    n = app_int(scm_tmp, n, v);
    app_str(scm_tmp, n, ")");
    return store(scm_tmp);
}

static scm_val binary(char *op, scm_val a, scm_val b)
{
    int n;
    if (!valid(a) || !valid(b))
        return 0;
    n = app_str(scm_tmp, 0, "(");
    n = app_str(scm_tmp, n, op);
    n = app_str(scm_tmp, n, " scmlibv");
    n = app_int(scm_tmp, n, a);
    n = app_str(scm_tmp, n, " scmlibv");
    n = app_int(scm_tmp, n, b);
    app_str(scm_tmp, n, ")");
    return store(scm_tmp);
}

scm_val scm_nil(void) { return store("'()"); }

scm_val scm_from_bool(int b)
{
    return store(b ? "#t" : "#f");
}

scm_val scm_from_int(int n)
{
    app_int(scm_tmp, 0, n);
    return store(scm_tmp);
}

scm_val scm_from_long(long n)
{
    app_long(scm_tmp, 0, n);
    return store(scm_tmp);
}

/* Quote s as a Scheme string literal into scm_buf
   (the caller then stores from a copy, since store
   reuses scm_buf).  Returns 0 when too long. */
static int quote(char *s, char *dst, int cap)
{
    int n;
    n = 0;
    dst[n++] = '"';
    while (*s) {
        if (n + 3 >= cap)
            return 0;
        if (*s == '"' || *s == '\\')
            dst[n++] = '\\';
        dst[n++] = *s++;
    }
    dst[n++] = '"';
    dst[n] = 0;
    return 1;
}

scm_val scm_from_string(char *s)
{
    static char q[SCM_BUFSZ - 32];
    if (!quote(s, q, sizeof(q)))
        return 0;
    return store(q);
}

scm_val scm_from_symbol(char *name)
{
    if (strlen(name) > 100)
        return 0;
    app_str(scm_tmp, app_str(scm_tmp, 0, "'"), name);
    return store(scm_tmp);
}

scm_val scm_from_char(int code)
{
    app_str(scm_tmp, app_int(scm_tmp,
        app_str(scm_tmp, 0, "(integer->char "), code), ")");
    return store(scm_tmp);
}

scm_val scm_from_byte(int n)
{
    app_str(scm_tmp, app_int(scm_tmp,
        app_str(scm_tmp, 0, "(->byte "), n), ")");
    return store(scm_tmp);
}

scm_val scm_from_word(int n)
{
    app_str(scm_tmp, app_int(scm_tmp,
        app_str(scm_tmp, 0, "(->word "), n), ")");
    return store(scm_tmp);
}

scm_val scm_from_ulong(unsigned long n)
{
    app_str(scm_tmp, app_ulong(scm_tmp,
        app_str(scm_tmp, 0, "(->long "), n), ")");
    return store(scm_tmp);
}

scm_val scm_from_bigint(char *decimal)
{
    if (strlen(decimal) > 100)
        return 0;
    app_str(scm_tmp, app_str(scm_tmp,
        app_str(scm_tmp, 0, "(->bigint "), decimal), ")");
    return store(scm_tmp);
}

scm_val scm_read(char *sexpr)
{
    if (strlen(sexpr) > SCM_BUFSZ - 32)
        return 0;
    return store(sexpr);
}

int scm_type(scm_val v)
{
    static char *preds[13];
    static int codes[13];
    int i;
    int r;
    if (!valid(v))
        return SCM_T_INVALID;
    preds[0] = "null?";      codes[0] = 1;
    preds[1] = "pair?";      codes[1] = 11;
    preds[2] = "string?";    codes[2] = 9;
    preds[3] = "symbol?";    codes[3] = 10;
    preds[4] = "procedure?"; codes[4] = 12;
    preds[5] = "char?";      codes[5] = 8;
    preds[6] = "byte?";      codes[6] = 4;
    preds[7] = "word?";      codes[7] = 5;
    preds[8] = "long?";      codes[8] = 6;
    preds[9] = "bigint?";    codes[9] = 7;
    preds[10] = "single?";   codes[10] = 13;
    preds[11] = "integer?";  codes[11] = 3;
    preds[12] = "number?";   codes[12] = 14;
    for (i = 0; i < 13; i++) {
        int n;
        n = app_str(scm_buf, 0, "(");
        n = app_str(scm_buf, n, preds[i]);
        n = app_str(scm_buf, n, " scmlibv");
        n = app_int(scm_buf, n, v);
        app_str(scm_buf, n, ")");
        r = scmeval(scm_buf);
        if (scmerr() == 0 && r != 0)
            return codes[i];
    }
    /* boolean has no predicate primitive */
    {
        int n;
        n = app_str(scm_buf, 0, "(or (eq? scmlibv");
        n = app_int(scm_buf, n, v);
        n = app_str(scm_buf, n, " #t) (eq? scmlibv");
        n = app_int(scm_buf, n, v);
        app_str(scm_buf, n, " #f))");
        r = scmeval(scm_buf);
        if (scmerr() == 0 && r != 0)
            return SCM_T_BOOL;
    }
    return SCM_T_OTHER;
}

int scm_to_int(scm_val v, int *out)
{
    int r;
    if (!valid(v))
        return -1;
    app_int(scm_buf, app_str(scm_buf, 0, "scmlibv"), v);
    r = scmeval(scm_buf);
    if (scmerr() != 0)
        return -1;
    *out = r;
    return 0;
}

int scm_to_long(scm_val v, long *out)
{
    char b[32];
    long n;
    int neg;
    int i;
    if (scm_to_sexpr(v, b, sizeof(b)) < 0)
        return -1;
    i = 0;
    neg = 0;
    if (b[i] == '-') { neg = 1; i++; }
    if (b[i] < '0' || b[i] > '9')
        return -1;
    n = 0;
    for (; b[i]; i++) {
        if (b[i] < '0' || b[i] > '9')
            return -1;
        n = n * 10 + (b[i] - '0');
    }
    *out = neg ? -n : n;
    return 0;
}

int scm_to_sexpr(scm_val v, char *buf, int cap)
{
    if (!valid(v))
        return -1;
    app_int(scm_tmp, app_str(scm_tmp, 0, "scmlibv"), v);
    return scmeval_sexpr(scm_tmp, buf, cap);
}

int scm_to_string(scm_val v, char *buf, int cap)
{
    int n;
    int i;
    int j;
    n = scm_to_sexpr(v, scm_buf, SCM_BUFSZ);
    if (n < 2 || scm_buf[0] != '"')
        return -1;
    j = 0;
    for (i = 1; i < n - 1; i++) {
        if (scm_buf[i] == '\\' && i + 1 < n - 1)
            i++;
        if (j + 1 >= cap)
            return -1;
        buf[j++] = scm_buf[i];
    }
    buf[j] = 0;
    return j;
}

int scm_equal(scm_val a, scm_val b)
{
    int r;
    if (!valid(a) || !valid(b))
        return -1;
    {
        int n;
        n = app_int(scm_buf,
            app_str(scm_buf, 0, "(equal? scmlibv"), a);
        n = app_str(scm_buf, n, " scmlibv");
        n = app_int(scm_buf, n, b);
        app_str(scm_buf, n, ")");
    }
    r = scmeval(scm_buf);
    return scmerr() != 0 ? -1 : r;
}

scm_val scm_cons(scm_val a, scm_val b)
{
    return binary("cons", a, b);
}

scm_val scm_car(scm_val v) { return unary("car", v); }
scm_val scm_cdr(scm_val v) { return unary("cdr", v); }

int scm_length(scm_val v)
{
    int r;
    if (!valid(v))
        return -1;
    app_str(scm_buf, app_int(scm_buf,
        app_str(scm_buf, 0, "(length scmlibv"), v), ")");
    r = scmeval(scm_buf);
    return scmerr() != 0 ? -1 : r;
}

static void ensure_helpers(void);

scm_val scm_list_ref(scm_val v, int i)
{
    int n;
    if (!valid(v))
        return 0;
    ensure_helpers();
    n = app_int(scm_tmp,
        app_str(scm_tmp, 0, "(scmlib-ref scmlibv"), v);
    n = app_str(scm_tmp, n, " ");
    n = app_int(scm_tmp, n, i);
    app_str(scm_tmp, n, ")");
    return store(scm_tmp);
}

/* append/reverse/list-ref are not primitives in
   this core; define them once in the Scheme world. */
static int scm_helpers_done;
static void ensure_helpers(void)
{
    if (scm_helpers_done)
        return;
    scmeval("(define (scmlib-append x y)"
            " (if (null? x) y"
            " (cons (car x) (scmlib-append (cdr x) y))))"
            " (define (scmlib-rev x acc)"
            " (if (null? x) acc"
            " (scmlib-rev (cdr x) (cons (car x) acc))))"
            " (define (scmlib-ref x i)"
            " (if (= i 0) (car x)"
            " (scmlib-ref (cdr x) (- i 1)))) 0");
    if (scmerr() == 0)
        scm_helpers_done = 1;
}

scm_val scm_append(scm_val a, scm_val b)
{
    ensure_helpers();
    return binary("scmlib-append", a, b);
}

scm_val scm_reverse(scm_val v)
{
    int n;
    if (!valid(v))
        return 0;
    ensure_helpers();
    n = app_int(scm_tmp,
        app_str(scm_tmp, 0, "(scmlib-rev scmlibv"), v);
    app_str(scm_tmp, n, " '())");
    return store(scm_tmp);
}

scm_val scm_list_from_ints(int *a, int n)
{
    int i;
    int pos;
    if (n < 0)
        return 0;
    pos = app_str(scm_buf, 0, "(list");
    for (i = 0; i < n; i++) {
        pos = app_int(scm_buf,
            app_str(scm_buf, pos, " "), a[i]);
        if (pos > SCM_BUFSZ - 48)
            return 0;
    }
    app_str(scm_buf, pos, ")");
    return store(scm_buf);
}

int scm_list_to_ints(scm_val v, int *a, int cap)
{
    int len;
    int i;
    scm_val cur;
    scm_val head;
    len = scm_length(v);
    if (len < 0 || len > cap)
        return -1;
    cur = v;
    for (i = 0; i < len; i++) {
        head = scm_car(cur);
        if (head == 0 || scm_to_int(head, &a[i]) != 0)
            return -1;
        scm_release(head);
        if (i + 1 < len) {
            head = scm_cdr(cur);
            if (cur != v)
                scm_release(cur);
            cur = head;
            if (cur == 0)
                return -1;
        }
    }
    if (cur != v)
        scm_release(cur);
    return len;
}

scm_val scm_string_to_list(scm_val v)
{
    return unary("string->list", v);
}

scm_val scm_list_to_string(scm_val v)
{
    return unary("list->string", v);
}

void scm_release(scm_val v)
{
    if (!valid(v))
        return;
    app_str(scm_buf, app_int(scm_buf,
        app_str(scm_buf, 0, "(set! scmlibv"), v), " '()) 0");
    scmeval(scm_buf);
    scm_used[v - 1] = 0;
}

int scm_collect(void)
{
    if (__cc_peek16(0x9000) != 0x4353)
        return -1;
    return __cc_scm_gate(68, 2, 0, 0);
}
