/* tgo15.c - Tiny Go VM call/defer/ret. */
#include "tgo.h"
int exec_call(int op, int arg, int t, int fr)
{
    int at, av, bt, bv;
    switch (op) {
        case OP_CALL: case OP_GO: {
            int fi, argc, aat[8], aav[8], i;
            fi = arg / 16; argc = arg % 16;
            for (i = argc - 1; i >= 0; i--) {
                popv(&at, &av);
                if (i < 8) { aat[i] = at; aav[i] = av; }
            }
            fr_pc[t][fr]++;
            if (op == OP_GO) {
                spawn_task(fi, argc, aat, aav, -1);
            } else {
                int nf;
                if (task_nfr[t] >= MAXFRAME) {
                    seterr("call depth exceeded");
                    break;
                }
                nf = task_nfr[t]++;
                fr_cl[t][nf] = -1;
                fr_func[t][nf] = fi;
                fr_pc[t][nf] = funcpc[fi];
                fr_discard[t][nf] = 0;
                def_n[t][nf] = 0;
                for (i = 0; i < MAXLOC; i++) {
                    loc_t[t][nf][i] = VT_NIL;
                    loc_v[t][nf][i] = 0;
                }
                for (i = 0; i < argc && i < MAXLOC; i++) {
                    loc_t[t][nf][i] = aat[i];
                    loc_v[t][nf][i] = aav[i];
                }
            }
            break;
        }
        case OP_CALLIND: case OP_GOIND: {
            int argc, aat[8], aav[8], i, fi;
            argc = arg;
            for (i = argc - 1; i >= 0; i--) {
                popv(&at, &av);
                if (i < 8) { aat[i] = at; aav[i] = av; }
            }
            popv(&at, &av);
            if (at != VT_FUNC) {
                seterr("call of non-function");
                break;
            }
            fi = av;
            fr_pc[t][fr]++;
            if (op == OP_GOIND) {
                if (fi >= 100)
                    spawn_task(cl_func[fi - 100], argc,
                               aat, aav, fi - 100);
                else spawn_task(fi, argc, aat, aav, -1);
            } else {
                int nf;
                if (task_nfr[t] >= MAXFRAME) {
                    seterr("call depth exceeded");
                    break;
                }
                nf = task_nfr[t]++;
                if (fi >= 100) {
                    fr_cl[t][nf] = fi - 100;
                    fi = cl_func[fi - 100];
                } else fr_cl[t][nf] = -1;
                fr_func[t][nf] = fi;
                fr_pc[t][nf] = funcpc[fi];
                fr_discard[t][nf] = 0;
                def_n[t][nf] = 0;
                for (i = 0; i < MAXLOC; i++) {
                    loc_t[t][nf][i] = VT_NIL;
                    loc_v[t][nf][i] = 0;
                }
                for (i = 0; i < argc && i < MAXLOC; i++) {
                    loc_t[t][nf][i] = aat[i];
                    loc_v[t][nf][i] = aav[i];
                }
            }
            break;
        }
        case OP_DEFER: {
            int argc, aat[3], aav[3], i, dn;
            argc = arg;
            for (i = argc - 1; i >= 0; i--) {
                popv(&at, &av);
                if (i < 3) { aat[i] = at; aav[i] = av; }
            }
            popv(&at, &av);
            dn = def_n[t][fr];
            if (dn < 2 && at == VT_FUNC) {
                def_f[t][fr][dn] = av;
                def_argc[t][fr][dn] = argc > 3 ? 3 : argc;
                for (i = 0; i < 3; i++) {
                    def_at[t][fr][dn][i] = aat[i];
                    def_av[t][fr][dn][i] = aav[i];
                }
                def_n[t][fr] = dn + 1;
            }
            fr_pc[t][fr]++;
            break;
        }
        case OP_RET: {
            if (def_n[t][fr] > 0) {
                int dn, fi, nf, i;
                dn = --def_n[t][fr];
                fi = def_f[t][fr][dn];
                if (fi < 0) {
                    /* deferred builtin: -1 println,
                     * -3 print, -2 close */
                    int i;
                    if (fi == -2) {
                        int chv;
                        chv = def_av[t][fr][dn][0];
                        if (def_at[t][fr][dn][0] == VT_CHAN) {
                            ch_closed[chv] = 1;
                            for (i = 0; i < MAXTASK; i++)
                                if (task_state[i] == TS_BLOCK &&
                                    task_waitch[i] == chv) {
                                    task_state[i] = TS_RUN;
                                    task_wait[i] = 0;
                                }
                        }
                    } else {
                        for (i = 0; i < def_argc[t][fr][dn]; i++) {
                            if (i) out_s(" ");
                            print_val(def_at[t][fr][dn][i],
                                      def_av[t][fr][dn][i]);
                        }
                        if (fi == -1) out_s("\r\n");
                    }
                    break;
                }
                if (task_nfr[t] >= MAXFRAME) {
                    seterr("call depth exceeded");
                    break;
                }
                nf = task_nfr[t]++;
                if (fi >= 100) {
                    fr_cl[t][nf] = fi - 100;
                    fi = cl_func[fi - 100];
                } else fr_cl[t][nf] = -1;
                fr_func[t][nf] = fi;
                fr_pc[t][nf] = funcpc[fi];
                fr_discard[t][nf] = 1;
                def_n[t][nf] = 0;
                for (i = 0; i < MAXLOC; i++) {
                    loc_t[t][nf][i] = VT_NIL;
                    loc_v[t][nf][i] = 0;
                }
                for (i = 0; i < def_argc[t][fr][dn]; i++) {
                    loc_t[t][nf][i] = def_at[t][fr][dn][i];
                    loc_v[t][nf][i] = def_av[t][fr][dn][i];
                }
                /* pc stays at RET; return value
                 * remains below on the stack */
                break;
            }
            popv(&at, &av);
            {
                int discard;
                discard = fr_discard[t][fr];
                task_nfr[t]--;
                if (task_nfr[t] <= 0) {
                    task_state[t] = TS_DONE;
                    if (t == 0) halted = 1;
                    return 2;
                }
                if (!discard) push(at, av);
            }
            break;
        }
        case OP_CLOSURE: {
            int fi, nc, ci, i, aat[4], aav[4];
            fi = arg / 16; nc = arg % 16;
            for (i = nc - 1; i >= 0; i--) {
                popv(&at, &av);
                aat[i] = at; aav[i] = av;
            }
            ci = -1;
            for (i = 0; i < 16; i++)
                if (!cl_used[i]) { ci = i; break; }
            if (ci < 0) { seterr("out of closures"); break; }
            cl_used[ci] = 1;
            cl_func[ci] = fi;
            cl_ncap[ci] = nc;
            for (i = 0; i < nc; i++) {
                cl_at[ci][i] = aat[i];
                cl_av[ci][i] = aav[i];
            }
            push(VT_FUNC, 100 + ci);
            fr_pc[t][fr]++; break;
        }
        default: return 0;
    }
    return 1;
}
