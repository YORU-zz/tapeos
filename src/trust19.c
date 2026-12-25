/* trust13.c - macros and format printing. */
#include "trust.h"
static int name_is(int name, char *s)
{ return s_eq(namebuf[name], s); }
void capture_reset(void) { caplen = 0; }
void capture_putc(int c)
{
    if (caplen < 255) capbuf[caplen++] = (char)c;
}
static void capture_s(char *s)
{
    int i;
    for (i = 0; s[i]; i++) capture_putc(s[i]);
}
void capture_val(int v, int debug)
{
    int i, len; char *s; char buf[12];
    if (vk[v] == V_REF) {
        capture_val(deref_val(v), debug);
        return;
    }
    if (vk[v] == V_INT || vk[v] == V_BOOL) {
        if (vk[v] == V_BOOL) {
            capture_s(vx[v] ? "true" : "false");
            return;
        }
        i = 11; buf[i] = 0;
        if (vx[v] == 0) buf[--i] = '0';
        {
            int x;
            x = vx[v] < 0 ? -vx[v] : vx[v];
            while (x > 0) {
                buf[--i] = '0' + x % 10;
                x /= 10;
            }
            if (vx[v] < 0) buf[--i] = '-';
        }
        capture_s(buf + i);
        return;
    }
    if (vk[v] == V_STRLIT || vk[v] == V_STRING) {
        s = str_chars(v, &len);
        if (debug) capture_putc('"');
        for (i = 0; i < len; i++)
            capture_putc(s[i] & 255);
        if (debug) capture_putc('"');
        return;
    }
    if (vk[v] == V_OPTION) {
        if (vy[v] == 0) { capture_s("None"); return; }
        capture_s("Some(");
        capture_val(newval(ekind[vx[v]][0],
                           ex[vx[v]][0],
                           ey[vx[v]][0]), 1);
        capture_putc(')');
        return;
    }
    if (vk[v] == V_RESULT) {
        capture_s(vy[v] ? "Ok(" : "Err(");
        capture_val(newval(ekind[vx[v]][0],
                           ex[vx[v]][0],
                           ey[vx[v]][0]), 1);
        capture_putc(')');
        return;
    }
    if (vk[v] == V_VEC) {
        capture_putc(vy[v] ? '(' : '[');
        for (i = 0; i < olen[vx[v]]; i++) {
            if (i) capture_s(", ");
            capture_val(newval(
                ekind[vx[v]][i], ex[vx[v]][i],
                ey[vx[v]][i]), 1);
        }
        capture_putc(vy[v] ? ')' : ']');
        return;
    }
    capture_s("()");
}
int capture_string(void)
{
    return make_string(capbuf, caplen);
}
