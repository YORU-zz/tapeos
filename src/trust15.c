/* trust15.c - builtin methods, second half. */
#include "trust.h"
static int name_is(int name, char *s)
{ return s_eq(namebuf[name], s); }
int builtin_method2(int recv_node, int recv,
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
    if (name_is(name, "contains")) {
        int av;
        av = eval(args, 0);
        if (vk[v] == V_VEC) {
            o = vx[v];
            for (i = 0; i < olen[o]; i++) {
                int ev;
                ev = newval(ekind[o][i], ex[o][i],
                            ey[o][i]);
                if (val_eq(ev, av)) return boolval(1);
            }
            return boolval(0);
        }
        if (vk[v] == V_STRING || vk[v] == V_STRLIT) {
            int la, lb, j;
            char *sa, *sb;
            sa = str_chars(v, &la);
            sb = str_chars(deref_val(av), &lb);
            for (i = 0; i + lb <= la; i++) {
                for (j = 0; j < lb; j++)
                    if (sa[i + j] != sb[j]) break;
                if (j == lb) return boolval(1);
            }
            return boolval(0);
        }
    }
    if (name_is(name, "first") ||
        name_is(name, "last") ||
        name_is(name, "get")) {
        if (vk[v] == V_VEC) {
            o = vx[v];
            i = name_is(name, "first") ? 0 :
                name_is(name, "last") ? olen[o] - 1 :
                vx[deref_val(eval(args, 0))];
            if (i < 0 || i >= olen[o])
                return newval(V_OPTION, 0, 0);
            {
                int ev;
                ev = newval(ekind[o][i], ex[o][i],
                            ey[o][i]);
                return newval(V_OPTION,
                              make_box(clone_val(ev)),
                              1);
            }
        }
    }
    if (name_is(name, "iter")) {
        if (bind >= 0 && !mutref) {
            int r;
            r = eval_receiver(recv_node, &bind,
                              &mutref);
            (void)r;
            /* return a fresh shared borrow */
            {
                int node2;
                node2 = newnode(N_UN, U_REF,
                                recv_node, 0);
                return eval(node2, 0);
            }
        }
        return recv;
    }
    if (name_is(name, "into_iter")) {
        if (bind >= 0)
            return eval(recv_node, 1);
        return v;
    }
    if (name_is(name, "collect"))
        return v;
    if (name_is(name, "map") ||
        name_is(name, "filter")) {
        int clos, o2;
        clos = eval(args, 0);
        if (vk[v] == V_OPTION) {
            if (vy[v] == 0) return v;
            i = newval(ekind[vx[v]][0],
                       ex[vx[v]][0], ey[vx[v]][0]);
            i = call_closure_value(clos, i);
            return newval(V_OPTION, make_box(i), 1);
        }
        if (vk[v] == V_RESULT) {
            if (vy[v] == 0) return v;
            i = newval(ekind[vx[v]][0],
                       ex[vx[v]][0], ey[vx[v]][0]);
            i = call_closure_value(clos, i);
            return newval(V_RESULT, make_box(i), 1);
        }
        if (vk[v] == V_VEC) {
            o = vx[v];
            o2 = make_box(unitval());
            okind[o2] = O_VEC; otype[o2] = -1;
            olen[o2] = 0;
            for (i = 0; i < olen[o]; i++) {
                int ev, rv;
                ev = newval(ekind[o][i], ex[o][i],
                            ey[o][i]);
                if (vk[recv] == V_REF) {
                    ev = newval(V_REF, vx[recv], 0);
                    vz[ev] = i + 1;
                    rv = call_closure_value(clos, ev);
                } else {
                    rv = call_closure_value(clos,
                                            clone_val(ev));
                }
                if (name_is(name, "filter")) {
                    if (val_truthy(rv)) {
                        ekind[o2][olen[o2]] =
                            ekind[o][i];
                        ex[o2][olen[o2]] = ex[o][i];
                        ey[o2][olen[o2]] = ey[o][i];
                        olen[o2]++;
                    }
                } else {
                    ekind[o2][olen[o2]] = vk[rv];
                    ex[o2][olen[o2]] = vx[rv];
                    ey[o2][olen[o2]] = vy[rv];
                    olen[o2]++;
                }
            }
            return newval(V_VEC, o2, 0);
        }
    }
    if (name_is(name, "chars") ||
        name_is(name, "bytes")) {
        int len, o2; char *s;
        s = str_chars(v, &len);
        o2 = make_box(unitval());
        okind[o2] = O_VEC; otype[o2] = -1;
        olen[o2] = 0;
        for (i = 0; i < len && i < MAXELEM; i++) {
            if (name_is(name, "chars")) {
                int sv;
                sv = make_string(s + i, 1);
                ekind[o2][olen[o2]] = vk[sv];
                ex[o2][olen[o2]] = vx[sv];
                ey[o2][olen[o2]] = vy[sv];
            } else {
                ekind[o2][olen[o2]] = V_INT;
                ex[o2][olen[o2]] = s[i] & 255;
                ey[o2][olen[o2]] = 0;
            }
            olen[o2]++;
        }
        return newval(V_VEC, o2, 0);
    }
    if (name_is(name, "trim") ||
        name_is(name, "to_uppercase") ||
        name_is(name, "to_lowercase")) {
        int len, a2, b2; char *s; char buf[128];
        s = str_chars(v, &len);
        a2 = 0; b2 = len;
        if (name_is(name, "trim")) {
            while (a2 < b2 && (s[a2] == ' ' ||
                   s[a2] == '\t' || s[a2] == '\n'))
                a2++;
            while (b2 > a2 && (s[b2-1] == ' ' ||
                   s[b2-1] == '\t' ||
                   s[b2-1] == '\n'))
                b2--;
        }
        if (b2 - a2 > 127) b2 = a2 + 127;
        for (i = a2; i < b2; i++) {
            int c;
            c = s[i] & 255;
            if (name_is(name, "to_uppercase") &&
                c >= 'a' && c <= 'z') c -= 32;
            if (name_is(name, "to_lowercase") &&
                c >= 'A' && c <= 'Z') c += 32;
            buf[i - a2] = (char)c;
        }
        return make_string(buf, b2 - a2);
    }
    if (name_is(name, "is_some"))
        return boolval(vk[v] == V_OPTION && vy[v]);
    if (name_is(name, "is_none"))
        return boolval(vk[v] == V_OPTION && !vy[v]);
    if (name_is(name, "is_ok"))
        return boolval(vk[v] == V_RESULT && vy[v]);
    if (name_is(name, "is_err"))
        return boolval(vk[v] == V_RESULT && !vy[v]);
    if (name_is(name, "unwrap") ||
        name_is(name, "expect")) {
        if (vk[v] == V_OPTION) {
            if (vy[v] == 0) {
                if (name_is(name, "expect") &&
                    args >= 0) {
                    int mv;
                    mv = deref_val(eval(args, 0));
                    print_val(mv, 0);
                    out_s("\r\n");
                }
                seterr("panic: called "
                       "Option::unwrap() on a "
                       "None value");
                return unitval();
            }
            i = newval(ekind[vx[v]][0],
                       ex[vx[v]][0], ey[vx[v]][0]);
            if (bind >= 0 &&
                is_owned_kind(vk[i]))
                return clone_val(i);
            return i;
        }
        if (vk[v] == V_RESULT) {
            if (vy[v] == 0) {
                seterr("panic: called "
                       "Result::unwrap() on an "
                       "Err value");
                return unitval();
            }
            i = newval(ekind[vx[v]][0],
                       ex[vx[v]][0], ey[vx[v]][0]);
            if (bind >= 0 &&
                is_owned_kind(vk[i]))
                return clone_val(i);
            return i;
        }
    }
    if (name_is(name, "unwrap_err")) {
        if (vk[v] == V_RESULT && vy[v] == 0) {
            i = newval(ekind[vx[v]][0],
                       ex[vx[v]][0], ey[vx[v]][0]);
            return i;
        }
        seterr("panic: called "
               "Result::unwrap_err() on an "
               "Ok value");
        return unitval();
    }
    if (name_is(name, "unwrap_or")) {
        int dflt;
        dflt = eval(args, 1);
        if (vk[v] == V_OPTION && vy[v]) {
            i = newval(ekind[vx[v]][0],
                       ex[vx[v]][0], ey[vx[v]][0]);
            return clone_val(i);
        }
        if (vk[v] == V_RESULT && vy[v]) {
            i = newval(ekind[vx[v]][0],
                       ex[vx[v]][0], ey[vx[v]][0]);
            return clone_val(i);
        }
        return dflt;
    }
    if (name_is(name, "abs"))
        return intval(vx[v] < 0 ? -vx[v] : vx[v]);
    if (name_is(name, "pow")) {
        int e, r;
        e = vx[deref_val(eval(args, 0))];
        r = 1;
        while (e-- > 0) r *= vx[v];
        return intval(r);
    }
    if (name_is(name, "min") || name_is(name, "max")) {
        int av;
        av = vx[deref_val(eval(args, 0))];
        if (name_is(name, "min"))
            return intval(vx[v] < av ? vx[v] : av);
        return intval(vx[v] > av ? vx[v] : av);
    }
    if (name_is(name, "clamp")) {
        int lo, hi;
        lo = vx[deref_val(eval(args, 0))];
        hi = vx[deref_val(eval(nnext[args], 0))];
        i = vx[v];
        if (i < lo) i = lo;
        if (i > hi) i = hi;
        return intval(i);
    }
    errline = nline[recv_node];
    err_name("error[E0599]: no method named ",
             name, " found for this type in "
             "Tiny Rust");
    return unitval();
}
