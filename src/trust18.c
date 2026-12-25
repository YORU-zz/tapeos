/* trust18.c - builtin methods, first half. */
#include "trust.h"
int builtin_method3(int recv_node, int recv,
                    int name, int args);
static int name_is(int name, char *s)
{ return s_eq(namebuf[name], s); }
static void append_str(int obj, char *s, int len)
{
    int oldlen, i, newoff;
    oldlen = olen[obj];
    newoff = char_used;
    if (char_used + oldlen + len + 1 > CHARPOOL) {
        seterr("string heap full");
        return;
    }
    for (i = 0; i < oldlen; i++)
        charpool[newoff + i] =
            charpool[ex[obj][0] + i];
    for (i = 0; i < len; i++)
        charpool[newoff + oldlen + i] = s[i];
    charpool[newoff + oldlen + len] = 0;
    char_used += oldlen + len + 1;
    ex[obj][0] = newoff;
    olen[obj] = oldlen + len;
}
int builtin_method(int recv_node, int recv,
                   int name, int args)
{
    int v, bind, mutref, o, i;
    bind = -1; mutref = 0;
    if (ntype[recv_node] == N_VAR)
        bind = find_binding(na[recv_node]);
    if (ntype[recv_node] == N_UN &&
        na[recv_node] == U_DEREF &&
        ntype[nb[recv_node]] == N_VAR) {
        int rb;
        rb = find_binding(na[nb[recv_node]]);
        if (rb >= 0 && vk[recv] == V_REF) {
            bind = vx[recv];
            mutref = vy[recv];
        }
    }
    v = deref_val(recv);
    if (name_is(name, "clone"))
        return clone_val(v);
    if (name_is(name, "to_string") ||
        name_is(name, "to_owned")) {
        if (vk[v] == V_STRLIT || vk[v] == V_STRING) {
            int len; char *s;
            s = str_chars(v, &len);
            return make_string(s, len);
        }
        if (vk[v] == V_BOOL)
            return make_string(vx[v] ? "true" :
                               "false",
                               vx[v] ? 4 : 5);
        {
            char buf[12]; int n, x;
            x = vx[v]; n = 0;
            if (x == 0) buf[n++] = '0';
            if (x < 0) { buf[n++] = '-'; x = -x; }
            {
                char rev[8]; int r;
                r = 0;
                while (x > 0) {
                    rev[r++] = '0' + x % 10;
                    x /= 10;
                }
                while (r > 0) buf[n++] = rev[--r];
            }
            buf[n] = 0;
            return make_string(buf, n);
        }
    }
    if (name_is(name, "len")) {
        if (vk[v] == V_VEC) return intval(olen[vx[v]]);
        if (vk[v] == V_STRING || vk[v] == V_STRLIT) {
            int len; str_chars(v, &len);
            return intval(len);
        }
    }
    if (name_is(name, "is_empty")) {
        if (vk[v] == V_VEC)
            return boolval(olen[vx[v]] == 0);
        if (vk[v] == V_STRING || vk[v] == V_STRLIT) {
            int len; str_chars(v, &len);
            return boolval(len == 0);
        }
    }
    if (name_is(name, "push_str") ||
        name_is(name, "push")) {
        check_mutable_receiver(recv_node, bind,
                               mutref);
        if (err) return unitval();
        if (vk[v] == V_STRING) {
            int len; char *s; char one[2];
            if (name_is(name, "push")) {
                int av;
                av = deref_val(eval(args, 0));
                one[0] = (char)vx[av]; one[1] = 0;
                append_str(vx[v], one, 1);
            } else {
                int av;
                av = deref_val(eval(args, 0));
                s = str_chars(av, &len);
                append_str(vx[v], s, len);
            }
            return unitval();
        }
        if (vk[v] == V_VEC) {
            o = vx[v];
            if (olen[o] >= MAXELEM) {
                seterr("panic: Vec capacity "
                       "exceeded in Tiny Rust");
                return unitval();
            }
            i = eval(args, 1);
            ekind[o][olen[o]] = vk[i];
            ex[o][olen[o]] = vx[i];
            ey[o][olen[o]] = vy[i];
            olen[o]++;
            return unitval();
        }
    }
    return builtin_method3(recv_node, recv,
                           name, args);
}
