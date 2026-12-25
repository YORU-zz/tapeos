/* trust20.c - builtin methods, middle. */
#include "trust.h"
int builtin_method2(int recv_node, int recv,
                    int name, int args);
static int name_is(int name, char *s)
{ return s_eq(namebuf[name], s); }
int builtin_method3(int recv_node, int recv,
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
    if (name_is(name, "pop")) {
        check_mutable_receiver(recv_node, bind,
                               mutref);
        if (err) return unitval();
        if (vk[v] == V_VEC) {
            o = vx[v];
            if (olen[o] == 0)
                return newval(V_OPTION, 0, 0);
            olen[o]--;
            i = newval(ekind[o][olen[o]],
                       ex[o][olen[o]],
                       ey[o][olen[o]]);
            return newval(V_OPTION, make_box(i), 1);
        }
        if (vk[v] == V_STRING) {
            o = vx[v];
            if (olen[o] == 0)
                return newval(V_OPTION, 0, 0);
            olen[o]--;
            i = intval(charpool[ex[o][0] +
                                olen[o]] & 255);
            return newval(V_OPTION, make_box(i), 1);
        }
    }
    if (name_is(name, "clear")) {
        check_mutable_receiver(recv_node, bind,
                               mutref);
        if (vk[v] == V_VEC) olen[vx[v]] = 0;
        if (vk[v] == V_STRING) olen[vx[v]] = 0;
        return unitval();
    }
    if (name_is(name, "reverse")) {
        check_mutable_receiver(recv_node, bind,
                               mutref);
        if (vk[v] == V_VEC) {
            o = vx[v];
            for (i = 0; i < olen[o] / 2; i++) {
                int j, tk, tx, ty;
                j = olen[o] - 1 - i;
                tk = ekind[o][i]; tx = ex[o][i];
                ty = ey[o][i];
                ekind[o][i] = ekind[o][j];
                ex[o][i] = ex[o][j];
                ey[o][i] = ey[o][j];
                ekind[o][j] = tk; ex[o][j] = tx;
                ey[o][j] = ty;
            }
        }
        return unitval();
    }
    if (name_is(name, "sort")) {
        check_mutable_receiver(recv_node, bind,
                               mutref);
        if (vk[v] == V_VEC) {
            o = vx[v];
            for (i = 0; i < olen[o]; i++) {
                int j;
                for (j = i + 1; j < olen[o]; j++) {
                    if (ex[o][j] < ex[o][i]) {
                        int tk, tx, ty;
                        tk = ekind[o][i];
                        tx = ex[o][i]; ty = ey[o][i];
                        ekind[o][i] = ekind[o][j];
                        ex[o][i] = ex[o][j];
                        ey[o][i] = ey[o][j];
                        ekind[o][j] = tk;
                        ex[o][j] = tx; ey[o][j] = ty;
                    }
                }
            }
        }
        return unitval();
    }
    return builtin_method2(recv_node, recv,
                           name, args);
}
