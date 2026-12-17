#include "tperl.h"
Arr *arr_new(void)
{
    Arr *a = (Arr *)halloc(sizeof(Arr));
    a->ref = 1; a->n = 0; a->cap = 0; a->v = 0;
    return a;
}

void arr_grow(Arr *a, int need)
{
    Val **nv;
    int i, nc;
    if (a->cap >= need) return;
    nc = a->cap ? a->cap * 2 : 8;
    while (nc < need) nc *= 2;
    nv = (Val **)halloc(nc * sizeof(Val *));
    for (i = 0; i < a->n; i++) nv[i] = a->v[i];
    if (a->v) hfree((char *)a->v);
    a->v = nv;
    a->cap = nc;
}

void arr_push(Arr *a, Val *v)
{
    arr_grow(a, a->n + 1);
    a->v[a->n++] = vinc(v);
}

void arr_set(Arr *a, int idx, Val *v)
{
    if (idx < 0) idx += a->n;
    if (idx < 0) { die_msg("Modification of non-creatable array value"); return; }
    arr_grow(a, idx + 1);
    while (a->n <= idx) a->v[a->n++] = 0;
    vdec(a->v[idx]);
    a->v[idx] = vinc(v);
}

Val *arr_get(Arr *a, int idx)
{
    if (!a) return 0;
    if (idx < 0) idx += a->n;
    if (idx < 0 || idx >= a->n) return 0;
    return a->v[idx];
}

void arr_clear(Arr *a)
{
    int i;
    if (!a) return;
    for (i = 0; i < a->n; i++) vdec(a->v[i]);
    a->n = 0;
}

void arr_dec(Arr *a)
{
    if (!a) return;
    if (--a->ref > 0) return;
    arr_clear(a);
    if (a->v) hfree((char *)a->v);
    hfree((char *)a);
}

Hash *hash_new(void)
{
    Hash *h = (Hash *)halloc(sizeof(Hash));
    h->ref = 1; h->n = 0; h->cap = 0;
    h->iter = 0; h->e = 0;
    return h;
}

int hash_find(Hash *h, char *key, int klen)
{
    int i;
    if (!h) return -1;
    for (i = 0; i < h->n; i++) {
        if (h->e[i].k->len == klen &&
            sncmp(h->e[i].k->s, key, klen) == 0)
            return i;
    }
    return -1;
}

Val *hash_get(Hash *h, Val *key)
{
    int i;
    if (!key) return 0;
    i = hash_find(h, key->s, key->len);
    return i < 0 ? 0 : h->e[i].v;
}

void hash_set(Hash *h, Val *key, Val *v)
{
    int i;
    HEnt *ne;
    if (!key) key = vstr("");
    i = hash_find(h, key->s, key->len);
    if (i >= 0) {
        vdec(h->e[i].v);
        h->e[i].v = vinc(v);
        return;
    }
    if (h->n >= h->cap) {
        int nc = h->cap ? h->cap * 2 : 8, j;
        ne = (HEnt *)halloc(nc * sizeof(HEnt));
        for (j = 0; j < h->n; j++) ne[j] = h->e[j];
        if (h->e) hfree((char *)h->e);
        h->e = ne;
        h->cap = nc;
    }
    h->e[h->n].k = vinc(key);
    h->e[h->n].v = vinc(v);
    h->n++;
}

void hash_clear(Hash *h)
{
    int i;
    if (!h) return;
    for (i = 0; i < h->n; i++) {
        vdec(h->e[i].k);
        vdec(h->e[i].v);
    }
    h->n = 0;
    h->iter = 0;
}

void hash_dec(Hash *h)
{
    if (!h) return;
    if (--h->ref > 0) return;
    hash_clear(h);
    if (h->e) hfree((char *)h->e);
    hfree((char *)h);
}

Val *vref_arr(Arr *a)
{
    char buf[40];
    Val *v;
    scpy(buf, "ARRAY(0x");
    fmt_long((long)a, buf + 8);
    scpy(buf + slen(buf), ")");
    v = vstr(buf);
    v->flg |= 2;
    v->num = (long)a;
    a->ref++;
    return v;
}

Val *vref_hash(Hash *h)
{
    char buf[40];
    Val *v;
    scpy(buf, "HASH(0x");
    fmt_long((long)h, buf + 7);
    scpy(buf + slen(buf), ")");
    v = vstr(buf);
    v->flg |= 4;
    v->num = (long)h;
    h->ref++;
    return v;
}







void scope_push(Sym *s, int kind)
{
    ScopeEnt *e;
    if (nscope >= MAXSCOPE) {
        die_msg("Scope too deep");
        return;
    }
    e = &scopepool[nscope++];
    e->sym = s;
    e->kind = kind;
    if (kind == 0) { e->old = s->sv; s->sv = 0; }
    else if (kind == 1) { e->old = s->av; s->av = arr_new(); }
    else { e->old = s->hv; s->hv = hash_new(); }
}

void scope_restore(int mark)
{
    ScopeEnt *e;
    while (nscope > mark) {
        e = &scopepool[--nscope];
        if (e->kind == 0) {
            vdec(e->sym->sv);
            e->sym->sv = (Val *)e->old;
        } else if (e->kind == 1) {
            arr_dec(e->sym->av);
            e->sym->av = (Arr *)e->old;
        } else {
            hash_dec(e->sym->hv);
            e->sym->hv = (Hash *)e->old;
        }
    }
}

void cfio_init(void)
{
    if (cfio_ready) return;
    cfio_ready = 1;
#ifdef __CC__
    __cc_cfio_setup(1, NULLP);
#else
    __cc_cfio_setup(2, NULLP);
#endif
}

int fh_open(char *name, int mode)
{
    int i, h;
    cfio_init();
    for (i = 3; i < MAXFH; i++)
        if (!fhs[i].used) break;
    if (i >= MAXFH) return -1;
    h = __cc_cfio_open(name, mode);
    if (!h) return -1;
    fhs[i].used = 1;
    fhs[i].handle = h;
    fhs[i].mode = mode == 'r' ? 1 : 2;
    fhs[i].eof = 0;
    sncpy(fhs[i].name, name, 15);
    return i;
}

