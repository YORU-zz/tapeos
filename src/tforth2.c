/* tforth2.c - Tiny Forth primitives */
#include "tforth.h"
int prim_exec_a(int id)
{
    int a, b, c, d, i;
    long t;
    sync_base();
    switch (id) {
    case 0: push(peekn(0)); break;
    case 1: pop(); break;
    case 2: a = pop(); b = pop(); push(a); push(b); break;
    case 3: push(peekn(1)); break;
    case 4: a = pop(); b = pop(); c = pop();
        push(b); push(a); push(c); break;
    case 5: a = pop(); b = pop(); c = pop();
        push(a); push(c); push(b); break;
    case 6: a = pop(); pop(); push(a); break;
    case 7: a = pop(); b = pop(); push(a); push(b); push(a); break;
    case 8: if (peekn(0)) push(peekn(0)); break;
    case 9: push(dsp); break;
    case 10: a = pop(); push(peekn(a)); break;
    case 11: a = pop();
        if (a < 0 || a >= dsp) { seterr("bad ROLL"); break; }
        b = dstack[dsp - 1 - a];
        for (i = dsp - 1 - a; i < dsp - 1; i++)
            dstack[i] = dstack[i + 1];
        dstack[dsp - 1] = b; break;
    case 12: a = peekn(1); b = peekn(0); push(a); push(b); break;
    case 13: pop(); pop(); break;
    case 14: a = pop(); b = pop(); c = pop(); d = pop();
        push(b); push(a); push(d); push(c); break;
    case 15: a = peekn(3); b = peekn(2); push(a); push(b); break;
    case 16: b = pop(); a = pop(); push(a + b); break;
    case 17: b = pop(); a = pop(); push(a - b); break;
    case 18: b = pop(); a = pop(); push(a * b); break;
    case 19: b = pop(); a = pop();
        if (b == 0) { seterr("divide by zero"); push(0); }
        else push(a / b); break;
    case 20: b = pop(); a = pop();
        if (b == 0) { seterr("divide by zero"); push(0); }
        else push(a % b); break;
    case 21: b = pop(); a = pop();
        if (b == 0) { seterr("divide by zero"); push(0); push(0); }
        else { push(a % b); push(a / b); } break;
    case 22: push(-pop()); break;
    case 23: a = pop(); push(a < 0 ? -a : a); break;
    case 24: b = pop(); a = pop(); push(a < b ? a : b); break;
    case 25: b = pop(); a = pop(); push(a > b ? a : b); break;
    case 26: push(pop() + 1); break;
    case 27: push(pop() - 1); break;
    case 28: push(pop() + 2); break;
    case 29: push(pop() - 2); break;
    case 30: push(pop() * 2); break;
    case 31: push(pop() / 2); break;
    case 32: b = pop(); a = pop(); push(a << b); break;
    case 33: b = pop(); a = pop();
        push((int)(((unsigned int)a) >> b)); break;
    case 34: b = pop(); a = pop(); push(a & b); break;
    case 35: b = pop(); a = pop(); push(a | b); break;
    case 36: b = pop(); a = pop(); push(a ^ b); break;
    case 37: push(~pop()); break;
    case 38: c = pop(); b = pop(); a = pop();
        if (c == 0) { seterr("divide by zero"); push(0); }
        else { t = (long)a * (long)b; push((int)(t / c)); } break;
    case 39: c = pop(); b = pop(); a = pop();
        if (c == 0) { seterr("divide by zero"); push(0); push(0); }
        else { t = (long)a * (long)b;
               push((int)(t % c)); push((int)(t / c)); } break;
    case 40: b = pop(); a = pop(); push(a == b ? -1 : 0); break;
    case 41: b = pop(); a = pop(); push(a != b ? -1 : 0); break;
    case 42: b = pop(); a = pop(); push(a < b ? -1 : 0); break;
    case 43: b = pop(); a = pop(); push(a > b ? -1 : 0); break;
    case 44: b = pop(); a = pop(); push(a <= b ? -1 : 0); break;
    case 45: b = pop(); a = pop(); push(a >= b ? -1 : 0); break;
    case 46: push(pop() == 0 ? -1 : 0); break;
    case 47: push(pop() != 0 ? -1 : 0); break;
    case 48: push(pop() < 0 ? -1 : 0); break;
    case 49: push(pop() > 0 ? -1 : 0); break;
    case 50: b = pop(); a = pop();
        push(((unsigned int)a) < ((unsigned int)b) ? -1 : 0); break;
    case 51: b = pop(); a = pop();
        push(((unsigned int)a) > ((unsigned int)b) ? -1 : 0); break;
    case 52: push(-1); break;
    case 53: push(0); break;
    case 54: push(fetch(pop())); break;
    case 55: a = pop(); b = pop(); store(a, b); break;
    case 56: push(cfetch(pop())); break;
    case 57: a = pop(); b = pop(); cstore(a, b); break;
    case 58: a = pop(); b = pop(); store(a, fetch(a) + b); break;
    case 59: push(here); break;
    case 60: allot(pop()); break;
    case 61: a = allot(2); store(a, pop()); break;
    case 62: a = here; cstore(a, pop()); here = a + 1; break;
    case 63: push(pop() * 2); break;
    default: break;
    }
    return 0;
}
int prim_exec_b(int id);
int prim_exec(int id)
{
    if (id < 64) return prim_exec_a(id);
    return prim_exec_b(id);
}
