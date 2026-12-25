/* tash23.c - TASH B27 trap (EXIT fires)
   and subshell rollback.  Split from
   tash21.c for the CC relocation limit. */
#include "tash.h"

/* ---- trap ---- */
static int trap_norm(char *in, char *out)
{
    int i;
    if (s_eq(in, "0")) {
        s_cpy(out, "EXIT");
        return 1;
    }
    if (in[0] == 'S' && in[1] == 'I' &&
        in[2] == 'G')
        in += 3;
    for (i = 0; i < 7 && in[i]; i++) {
        int c;
        c = in[i] & 255;
        if (c >= 'a' && c <= 'z')
            c -= 32;
        out[i] = c;
    }
    out[i] = 0;
    return s_eq(out, "EXIT") ||
        s_eq(out, "HUP") || s_eq(out, "INT") ||
        s_eq(out, "QUIT") || s_eq(out, "ILL") ||
        s_eq(out, "TRAP") || s_eq(out, "ABRT") ||
        s_eq(out, "BUS") || s_eq(out, "FPE") ||
        s_eq(out, "KILL") || s_eq(out, "USR1") ||
        s_eq(out, "SEGV") || s_eq(out, "USR2") ||
        s_eq(out, "PIPE") || s_eq(out, "ALRM") ||
        s_eq(out, "TERM") || s_eq(out, "CHLD") ||
        s_eq(out, "CONT") || s_eq(out, "STOP") ||
        s_eq(out, "TSTP") || s_eq(out, "TTIN") ||
        s_eq(out, "TTOU");
}
static int trap_find(char *name)
{
    int i;
    for (i = 0; i < ntrap; i++)
        if (s_eq(trap_name[i], name))
            return i;
    return -1;
}
static void trap_print(int i)
{
    out_s("trap -- '");
    out_s(trap_act[i]);
    out_s("' ");
    out_s(trap_name[i]);
    out_c('\n');
}
static int trap_builtin(int argc, char **argv)
{
    int i;
    int status;
    char name[8];
    status = 0;
    if (argc == 1) {
        for (i = 0; i < ntrap; i++)
            trap_print(i);
        return 0;
    }
    if (argc == 2 && trap_norm(argv[1], name)) {
        i = trap_find(name);
        if (i >= 0)
            trap_print(i);
        return 0;
    }
    /* trap action signal...; only EXIT is ever
       delivered (single process, no asynchronous
       signals: documented empty cell); other
       actions are stored and listed. */
    for (i = 2; i < argc; i++) {
        int j;
        if (!trap_norm(argv[i], name)) {
            out_s("TASH: trap: ");
            out_s(argv[i]);
            out_s(": bad signal\n");
            status = 1;
            continue;
        }
        j = trap_find(name);
        if (s_eq(argv[1], "-")) {
            if (j >= 0) {
                ntrap--;
                s_cpy(trap_name[j],
                      trap_name[ntrap]);
                s_cpy(trap_act[j],
                      trap_act[ntrap]);
            }
            continue;
        }
        if (j < 0) {
            if (ntrap >= MAXTRAP) {
                out_s("TASH: trap: table full\n");
                status = 1;
                continue;
            }
            j = ntrap;
            ntrap++;
            s_cpy(trap_name[j], name);
        }
        s_ncpy(trap_act[j], argv[1], 40);
    }
    return status;
}
void run_exit_trap(void)
{
    int i;
    int save_status;
    if (trap_running)
        return;
    i = trap_find("EXIT");
    if (i < 0 || !trap_act[i][0])
        return;
    trap_running = 1;
    save_status = last_status;
    flow = 0;
    exec_list_str(trap_act[i]);
    trap_running = 0;
    if (flow != 4) {
        flow = 0;
        last_status = save_status;
    }
}

/* ---- subshell rollback ---- */
static void ss_save(void)
{
    int i;
    ss_nvar = nvar;
    ss_curframe = curframe;
    ss_nextframe = nextframe;
    for (i = 0; i < MAXVAR; i++) {
        s_cpy(ss_vname[i], vname[i]);
        s_cpy(ss_vval[i], vval[i]);
        ss_vexp[i] = vexp[i];
        ss_vframe[i] = vframe[i];
    }
    ss_npos = npos;
    s_cpy(ss_posname, posname);
    for (i = 0; i < 5; i++)
        s_cpy(ss_posargs[i], posargs[i]);
    ss_nfunc = nfunc;
    for (i = 0; i < MAXFUNC; i++) {
        ss_fstart[i] = fstart[i];
        ss_fend[i] = fend[i];
        ss_fname0[i] = fname[i][0];
    }
    ss_flags[0] = errexit;
    ss_flags[1] = nounset;
    ss_flags[2] = xtrace;
    ss_flags[3] = loop_depth;
    ss_nalias = nalias;
    for (i = 0; i < MAXALIAS; i++) {
        s_cpy(ss_alias_name[i], alias_name[i]);
        s_cpy(ss_alias_val[i], alias_val[i]);
    }
    ss_ntrap = ntrap;
    for (i = 0; i < MAXTRAP; i++) {
        s_cpy(ss_trap_name[i], trap_name[i]);
        s_cpy(ss_trap_act[i], trap_act[i]);
    }
}
static void ss_restore(void)
{
    int i;
    nvar = ss_nvar;
    curframe = ss_curframe;
    nextframe = ss_nextframe;
    for (i = 0; i < MAXVAR; i++) {
        s_cpy(vname[i], ss_vname[i]);
        s_cpy(vval[i], ss_vval[i]);
        vexp[i] = ss_vexp[i];
        vframe[i] = ss_vframe[i];
    }
    npos = ss_npos;
    s_cpy(posname, ss_posname);
    for (i = 0; i < 5; i++)
        s_cpy(posargs[i], ss_posargs[i]);
    nfunc = ss_nfunc;
    for (i = 0; i < MAXFUNC; i++) {
        fstart[i] = ss_fstart[i];
        fend[i] = ss_fend[i];
        fname[i][0] = ss_fname0[i];
    }
    errexit = ss_flags[0];
    nounset = ss_flags[1];
    xtrace = ss_flags[2];
    loop_depth = ss_flags[3];
    nalias = ss_nalias;
    for (i = 0; i < MAXALIAS; i++) {
        s_cpy(alias_name[i], ss_alias_name[i]);
        s_cpy(alias_val[i], ss_alias_val[i]);
    }
    ntrap = ss_ntrap;
    for (i = 0; i < MAXTRAP; i++) {
        s_cpy(trap_name[i], ss_trap_name[i]);
        s_cpy(trap_act[i], ss_trap_act[i]);
    }
}
/* One snapshot level: a subshell nested inside
   a subshell (or a command substitution inside
   one) shares the outer snapshot, so its
   changes leak only into the outer subshell
   and the outermost rollback stays exact. */
int subshell_exec(int s, int e)
{
    int status;
    int outer;
    outer = ss_depth == 0;
    if (outer)
        ss_save();
    ss_depth++;
    status = exec_list(s, e);
    ss_depth--;
    if (flow) {
        if (flow == 4)
            status = exit_status;
        flow = 0;
        flow_n = 0;
    }
    if (outer)
        ss_restore();
    last_status = status;
    return status;
}
int exec_subshell_str(char *src)
{
    int status;
    int outer;
    outer = ss_depth == 0;
    if (outer)
        ss_save();
    ss_depth++;
    status = exec_list_str(src);
    ss_depth--;
    if (flow) {
        if (flow == 4)
            status = exit_status;
        flow = 0;
        flow_n = 0;
    }
    if (outer)
        ss_restore();
    last_status = status;
    return status;
}

int tash23_builtin(int argc, char **argv,
                   int *handled)
{
    *handled = 1;
    if (s_eq(argv[0], "trap"))
        return trap_builtin(argc, argv);
    *handled = 0;
    return 127;
}
