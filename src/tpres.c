/* tpres.c - TPERL resident core.  Functions that
   receive string-literal pointers from overlay
   code must live here: a literal in an overlay TU
   is overwritten when another overlay is loaded
   into the seat, so the callee reading it must
   not switch overlays. */
#include "tperl.h"

int slen(char *s)
{
    int n = 0;
    while (s[n]) n++;
    return n;
}

int scmp(char *a, char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return (unsigned char)*a - (unsigned char)*b;
}

int sncmp(char *a, char *b, int n)
{
    int i;
    for (i = 0; i < n; i++) {
        if (a[i] != b[i] || !a[i])
            return (unsigned char)a[i] -
                   (unsigned char)b[i];
    }
    return 0;
}

void scpy(char *d, char *s)
{
    while ((*d++ = *s++) != 0) ;
}

void sncpy(char *d, char *s, int n)
{
    int i;
    for (i = 0; i < n && s[i]; i++) d[i] = s[i];
    d[i] = 0;
}

int isdig(int c) { return c >= '0' && c <= '9'; }

int isalpha_(int c)
{
    return (c >= 'a' && c <= 'z') ||
           (c >= 'A' && c <= 'Z') || c == '_';
}

int isalnum_(int c)
{
    return isalpha_(c) || isdig(c);
}

void smove(void *d, void *src, int n)
{
    char *dd = (char *)d;
    char *ss = (char *)src;
    int i;
    if (dd < ss) {
        for (i = 0; i < n; i++) dd[i] = ss[i];
    } else {
        for (i = n - 1; i >= 0; i--) dd[i] = ss[i];
    }
}

int tolower_(int c)
{
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

int toupper_(int c)
{
    if (c >= 'a' && c <= 'z') return c - 32;
    return c;
}

void heap_init(char *base, char *top)
{
    heap_base = base;
    top = base + ((top - base) & ~(HDRSZ - 1));
    heap_top = top;
    *(int *)base = (int)(top - base);
}

char *halloc(int n)
{
    char *q;
    int sz, bsz;
    n = (n + HDRSZ - 1) & ~(HDRSZ - 1);
    if (n < 8) n = 8;
    q = heap_base;
    while (q < heap_top) {
        bsz = *(int *)q;
        sz = bsz & ~1;
        if (sz <= 0) break;
        if (!(bsz & 1) && sz >= n + HDRSZ) {
            if (sz >= n + HDRSZ + 8) {
                *(int *)(q + n + HDRSZ) = sz - n - HDRSZ;
                *(int *)q = (n + HDRSZ) | 1;
            } else {
                *(int *)q = sz | 1;
            }
            return q + HDRSZ;
        }
        q += sz;
    }
    die_msg("Out of memory");
    return NULLP;
}

void hfree(char *ptr)
{
    char *q, *r;
    int sz;
    if (!ptr) return;
    q = ptr - HDRSZ;
    *(int *)q &= ~1;
    q = heap_base;
    while (q < heap_top) {
        sz = *(int *)q & ~1;
        if (sz <= 0) break;
        r = q + sz;
        if (!(*(int *)q & 1) && r < heap_top &&
            !(*(int *)r & 1)) {
            *(int *)q = sz + (*(int *)r & ~1);
            continue;
        }
        q = r;
    }
}

void out_ch(int c)
{
    if (c == '\n' && out_prev != '\r')
        __cc_conout('\r');
    __cc_conout(c);
    out_prev = c;
}

void out_str(char *s)
{
    while (*s) out_ch((unsigned char)*s++);
}

void out_val(Val *v)
{
    int i;
    if (!v) return;
    for (i = 0; i < v->len; i++)
        out_ch((unsigned char)v->s[i]);
}

void vparse_num(Val *v)
{
    char *s = v->s;
    long n = 0;
    int neg = 0, frac = 0, fd = 0, any = 0;
    v->num = 0;
    v->flg &= ~1;
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '-') { neg = 1; s++; }
    else if (*s == '+') s++;
    while (isdig(*s)) {
        n = n * 10 + (*s - '0');
        s++; any = 1;
    }
    if (*s == '.' && isdig(s[1])) {
        s++;
        while (isdig(*s) && fd < 3) {
            frac = frac * 10 + (*s - '0');
            fd++; s++;
        }
        while (fd < 3) { frac *= 10; fd++; }
        while (isdig(*s)) s++;
        if (frac) {
            v->flg |= 1;
            n = n * 1000 + frac;
        }
        any = 1;
    }
    if (!any) { v->num = 0; v->flg &= ~1; return; }
    v->num = neg ? -n : n;
}

Val *val_alloc(int len)
{
    Val *v = (Val *)halloc(sizeof(Val) + len);
    v->ref = 1;
    v->len = len;
    v->flg = 0;
    v->num = 0;
    v->s[len] = 0;
    return v;
}

Val *vnew(char *s, int len)
{
    Val *v = val_alloc(len);
    int i;
    for (i = 0; i < len; i++) v->s[i] = s[i];
    vparse_num(v);
    return v;
}

Val *vstr(char *s) { return vnew(s, slen(s)); }

char *fmt_long(long n, char *buf)
{
    char tmp[16];
    int i = 0, j = 0;
    unsigned long u;
    if (n < 0) { buf[j++] = '-'; u = (unsigned long)(-n); }
    else u = (unsigned long)n;
    if (u == 0) tmp[i++] = '0';
    while (u) { tmp[i++] = '0' + (int)(u % 10); u /= 10; }
    while (i) buf[j++] = tmp[--i];
    buf[j] = 0;
    return buf;
}

Val *vnum_long(long n)
{
    char buf[20];
    Val *v = vstr(fmt_long(n, buf));
    v->num = n;
    v->flg &= ~1;
    return v;
}

Val *vmilli_long(long m)
{
    char buf[24], *q;
    long ip, fp;
    Val *v;
    if (m % 1000 == 0) return vnum(m / 1000);
    ip = m / 1000;
    fp = m % 1000;
    if (fp < 0) fp = -fp;
    if (m < 0 && ip == 0) {
        buf[0] = '-'; buf[1] = '0'; buf[2] = 0;
    } else fmt_long(ip, buf);
    q = buf + slen(buf);
    *q++ = '.';
    *q++ = '0' + (int)(fp / 100);
    *q++ = '0' + (int)((fp / 10) % 10);
    *q++ = '0' + (int)(fp % 10);
    *q = 0;
    while (q[-1] == '0') *--q = 0;
    v = vstr(buf);
    v->num = m;
    v->flg |= 1;
    return v;
}

Val *vinc(Val *v)
{
    if (v) v->ref++;
    return v;
}

Sym *sym_find(char *name)
{
    int i;
    for (i = 0; i < nsym; i++)
        if (scmp(sympool[i].name, name) == 0)
            return &sympool[i];
    return 0;
}

Sym *sym_get(char *name)
{
    Sym *s = sym_find(name);
    if (s) return s;
    if (nsym >= MAXSYM) {
        die_msg("Too many symbols");
        return &sympool[0];
    }
    s = &sympool[nsym++];
    sncpy(s->name, name, 15);
    s->sv = 0; s->av = 0; s->hv = 0; s->next = 0;
    return s;
}

void qualify(char *name, char *out)
{
    int i;
    for (i = 0; name[i]; i++)
        if (name[i] == ':' && name[i+1] == ':') {
            sncpy(out, name, 15);
            return;
        }
    if (scmp(curpkg, "main") == 0 ||
        scmp(name, "_") == 0 ||
        scmp(name, "ARGV") == 0 ||
        scmp(name, "INC") == 0 ||
        scmp(name, "ENV") == 0 ||
        scmp(name, "a") == 0 ||
        scmp(name, "b") == 0) {
        sncpy(out, name, 15);
        return;
    }
    sncpy(out, curpkg, 9);
    if (slen(out) < 13) {
        scpy(out + slen(out), "::");
        sncpy(out + slen(out), name,
              15 - slen(out));
    }
    out[15] = 0;
}

Sym *var_sym(char *name)
{
    char q[16];
    qualify(name, q);
    return sym_get(q);
}

Arr *sym_arr(Sym *s)
{
    if (!s->av) s->av = arr_new();
    return s->av;
}

Hash *sym_hash(Sym *s)
{
    if (!s->hv) s->hv = hash_new();
    return s->hv;
}

void skip(void)
{
    for (;;) {
        while (*p == ' ' || *p == '\t' ||
               *p == '\n' || *p == '\r' ||
               *p == '\f')
            p++;
        if (*p == '#') {
            while (*p && *p != '\n') p++;
            continue;
        }
        if (p[0] == '=' && isalpha_(p[1]) &&
            (p == cur_src_start ||
             p[-1] == '\n')) {
            /* POD: skip to =cut */
            while (*p) {
                if (sncmp(p, "=cut", 4) == 0) {
                    while (*p && *p != '\n') p++;
                    break;
                }
                while (*p && *p != '\n') p++;
                if (*p) p++;
            }
            continue;
        }
        break;
    }
}

int at_eof(void) { skip(); return *p == 0; }

int peek_ch(int c) { skip(); return *p == c; }

int eat_ch(int c)
{
    skip();
    if (*p == c) { p++; return 1; }
    return 0;
}

void expect_ch(int c)
{
    if (!eat_ch(c)) {
        char buf[32];
        scpy(buf, "Syntax error: expected ");
        buf[23] = c; buf[24] = 0;
        die_msg(buf);
    }
}

int read_ident(char *buf, int max)
{
    int n = 0;
    skip();
    while (isalnum_(*p) ||
           (p[0] == ':' && p[1] == ':' &&
            isalpha_(p[2]))) {
        if (p[0] == ':') {
            if (n < max - 2) {
                buf[n++] = ':';
                buf[n++] = ':';
            }
            p += 2;
        } else {
            if (n < max - 1) buf[n++] = *p;
            p++;
        }
    }
    buf[n] = 0;
    return n;
}

int peek_word(char *w)
{
    char buf[24];
    char *save = p;
    int r;
    read_ident(buf, 24);
    r = scmp(buf, w) == 0;
    p = save;
    return r;
}

int eat_word(char *w)
{
    char *save = p;
    if (peek_word(w)) {
        read_ident(w, 24);
        return 1;
    }
    p = save;
    return 0;
}

void die_msg(char *m)
{
    if (flow == 4) return;
    sncpy(errmsg, m, 95);
    flow = 4;
    exitcode = 255;
}

void sb_init(SBuf *b)
{
    b->cap = 128;
    b->n = 0;
    b->s = halloc(b->cap);
    b->s[0] = 0;
}

void sb_addn(SBuf *b, char *s, int n)
{
    int i;
    if (b->n + n + 1 > b->cap) {
        char *ns;
        int nc = b->cap;
        while (b->n + n + 1 > nc) nc *= 2;
        ns = halloc(nc);
        for (i = 0; i < b->n; i++) ns[i] = b->s[i];
        hfree(b->s);
        b->s = ns;
        b->cap = nc;
    }
    for (i = 0; i < n; i++) b->s[b->n++] = s[i];
    b->s[b->n] = 0;
}

void sb_add(SBuf *b, char *s)
{
    sb_addn(b, s, slen(s));
}

void sb_ch(SBuf *b, int c)
{
    char t[2];
    t[0] = c; t[1] = 0;
    sb_addn(b, t, 1);
}

Val *sb_val(SBuf *b)
{
    Val *v = vnew(b->s, b->n);
    hfree(b->s);
    return v;
}

Val *cap_val(int i)
{
    if (i < 0 || i > 9 || cap_s[i] < 0) return 0;
    return vnew(cap_base + cap_s[i],
                cap_e[i] - cap_s[i]);
}

void lv_copy(LvEnt *d, LvEnt *s)
{
    d->kind = s->kind; d->sym = s->sym;
    d->arr = s->arr; d->hash = s->hash;
    d->idx = s->idx; d->key = s->key;
}
