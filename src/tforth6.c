/* tforth6.c - Tiny Forth primitives (second half) */
#include "tforth.h"
int prim_exec_b(int id)
{
    int a, b, c, d, i;
    long t;
    sync_base();
    switch (id) {
    case 64: push(pop() + 2); break;
    case 65: push(pop() + 1); break;
    case 66: break;
    case 67: c = pop(); b = pop(); a = pop();
        for (i = 0; i < c; i++) cstore(b + i, cfetch(a + i));
        break;
    case 68: c = pop(); b = pop(); a = pop();
        for (i = 0; i < b; i++) cstore(a + i, c);
        break;
    case 69: b = pop(); a = pop();
        for (i = 0; i < b; i++) cstore(a + i, 0);
        break;
    case 70: a = pop(); push(a + 1); push(cfetch(a)); break;
    case 71: a = pop(); push(fetch(a + 2)); push(fetch(a)); break;
    case 72: a = pop(); b = pop(); c = pop();
        store(a, b); store(a + 2, c); break;
    case 73: here = align2(here); break;
    case 74: push(align2(pop())); break;
    case 75: out_n(pop(), 0); __cc_conout(' '); break;
    case 76: out_n(pop(), 1); __cc_conout(' '); break;
    case 77: out_s("<"); out_n(dsp, 0); out_s("> ");
        for (i = 0; i < dsp; i++) {
            out_n(dstack[i], 0); __cc_conout(' ');
        }
        break;
    case 78: __cc_conout(pop() & 255); break;
    case 79: out_s("\r\n"); break;
    case 80: __cc_conout(' '); break;
    case 81: a = pop(); for (i = 0; i < a; i++) __cc_conout(' ');
        break;
    case 82: b = pop(); a = pop();
        for (i = 0; i < b; i++) __cc_conout(cfetch(a + i));
        break;
    case 83: push(__cc_keyin() & 255); break;
    case 84: b = pop(); a = pop();
        if (b > 200) b = 200;
        c = __cc_getlin(linebuf, b);
        if (c < 0) c = 0;
        for (i = 0; i < c; i++) cstore(a + i, linebuf[i]);
        push(c); break;
    case 85: b = pop(); a = pop();
        /* .R: crude width via leading spaces */
        {
            char tmp[20]; int n; int save;
            /* count digits by rendering length */
            n = 0; c = a < 0 ? -a : a;
            if (c == 0) n = 1;
            while (c > 0) { n++; c = c / base; }
            if (a < 0) n++;
            for (i = n; i < b; i++) __cc_conout(' ');
            out_n(a, 0);
            save = tmp[0]; tmp[0] = save;
        }
        break;
    case 86: b = pop(); a = pop();
        {
            unsigned int u; int n;
            u = (unsigned int)a; n = 0;
            if (u == 0) n = 1;
            while (u > 0) { n++; u = u / (unsigned int)base; }
            for (i = n; i < b; i++) __cc_conout(' ');
            out_n(a, 1);
        }
        break;
    case 87: rpush(pop()); break;
    case 88: push(rpop()); break;
    case 89: push(rsp > 0 ? rstack[rsp - 1] : 0); break;
    case 90: b = pop(); a = pop(); rpush(a); rpush(b); break;
    case 91: b = rpop(); a = rpop(); push(a); push(b); break;
    case 92: push(rsp > 1 ? rstack[rsp - 2] : 0);
        push(rsp > 0 ? rstack[rsp - 1] : 0); break;
    case 93: a = pop();
        if (a < 0 || a >= ndict) seterr("bad xt");
        else execute_word(a);
        break;
    case 94: byeflag = 1; break;
    case 95: dsp = 0; rsp = 0; seterr("abort"); break;
    case 96:
        for (i = 0; i < ndict; i++) {
            out_s(dname[i]); __cc_conout(' ');
        }
        out_s("\r\n"); break;
    case 97: push(0); break;
    case 98: base = 16; store(0, 16); break;
    case 99: base = 10; store(0, 10); break;
    case 100: a = pop();
        if (a < 0 || a >= ndict) { seterr("bad xt"); push(0); }
        else push(darg[a]);
        break;
    case 101: b = pop(); a = pop();
        {
            char *save; int sl, sp;
            if (b > SRCSZ - 1) b = SRCSZ - 1;
            for (i = 0; i < b; i++) incbuf[i] = cfetch(a + i);
            incbuf[b] = 0;
            save = inp; sl = inlen; sp = inpos;
            interpret(incbuf, b);
            inp = save; inlen = sl; inpos = sp;
        }
        break;
    case 102: push(DSPACESZ - here); break;
    case 103: push(__cc_peek(pop()) & 255); break;
    case 104: a = pop(); b = pop(); __cc_poke(a, b); break;
    case 105: push(__cc_peek16(pop())); break;
    case 106: a = pop(); b = pop(); __cc_poke16(a, b); break;
    case 107: push(progargc); break;
    case 108: a = pop();
        if (a < 0 || a >= progargc) { push(here); push(0); }
        else {
            char *s; int n;
            s = progargv[a]; n = s_len(s);
            for (i = 0; i < n; i++) cstore(here + i, s[i]);
            push(here); push(n);
        }
        break;
    case 109: c = pop(); b = pop(); a = pop();
        push((a >= b && a < c) ? -1 : 0); break;
    case 110: return 1;
    case 111: a = pop(); push(a); push(a < 0 ? -1 : 0); break;
    case 112: /* D+ */
        {
            long x, y;
            b = pop(); a = pop(); d = pop(); c = pop();
            x = ((long)b << 16) | (long)((unsigned int)a);
            y = ((long)d << 16) | (long)((unsigned int)c);
            t = x + y;
            push((int)t); push((int)(t >> 16));
        }
        break;
    case 113: /* D- */
        {
            long x, y;
            b = pop(); a = pop(); d = pop(); c = pop();
            x = ((long)b << 16) | (long)((unsigned int)a);
            y = ((long)d << 16) | (long)((unsigned int)c);
            t = y - x;
            push((int)t); push((int)(t >> 16));
        }
        break;
    case 114: push(rsp > 0 ? rstack[rsp - 1] : 0); break;
    case 115: push(rsp > 2 ? rstack[rsp - 3] : 0); break;
    case 116: a = pop(); out_n(fetch(a), 0);
        __cc_conout(' '); break;
    case 117: b = pop(); a = pop();
        for (i = 0; i < b; i++) {
            int save;
            save = base; base = 16;
            out_n(cfetch(a + i), 1);
            base = save;
            __cc_conout(' ');
            if ((i & 15) == 15) out_s("\r\n");
        }
        break;
    case 118: a = pop();
        for (i = 0; i < a; i++) {
            int j;
            for (j = 0; j < 400; j++) { }
        }
        break;
    case 119:
        rndseed = rndseed * 25173 + 13849;
        push((rndseed >> 8) & 32767); break;
    case 120: rndseed = pop(); break;
    case 121: b = pop(); a = pop();
        {
            char fn[16]; int n;
            n = b > 15 ? 15 : b;
            for (i = 0; i < n; i++) fn[i] = cfetch(a + i);
            fn[n] = 0;
            n = load_file(fn, incbuf, 1024);
            if (n < 0) seterr("include load error");
            else {
                char *save; int sl, sp;
                save = inp; sl = inlen; sp = inpos;
                interpret(incbuf, n);
                inp = save; inlen = sl; inpos = sp;
            }
        }
        break;
    case 122: seterr("SEE needs a name"); break;
    case 123: dsp = 0; rsp = 0; break;
    case 124: dsp = 0; break;
    default: seterr("bad primitive"); break;
    }
    return 0;
}
