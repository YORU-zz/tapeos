/* tash16.c - TASH dispatch */
#include "tash.h"
int exec_command_dispatch(int argc, char **argv,
                          int has_out, char *redir_out,
                          int redir_append, int has_in,
                          char *redir_in)
{
    int status;
    int handled;
    int fi;
    int savecap;
    int savelen;
    char *savebuf;
    int saveinon;
    int saveinpos;
    int saveinlen;
    char *savein;
    int dd;
    dd = disp_depth < 2 ? disp_depth : 1;
    disp_depth++;
    savebuf = disp_savebuf[dd];
    savein = disp_savein[dd];
    if (argc == 0) {
        disp_depth--;
        return last_status;
    }
    if (xtrace) {
        int i;
        out_s("+ ");
        for (i = 0; i < argc; i++) {
            if (i)
                out_c(' ');
            out_s(argv[i]);
        }
        out_c('\n');
    }
    saveinon = inon;
    saveinpos = inpos;
    saveinlen = inlen;
    s_ncpy(savein, inbuf, INSZ);
    if (has_in == 2) {
        expand_heredoc(heredoc_idx, inbuf, INSZ);
        inlen = s_len(inbuf);
        inpos = 0;
        inon = 1;
    } else if (has_in) {
        if (load_file(redir_in, inbuf, INSZ) < 0) {
            out_s("TASH: cannot open ");
            out_s(redir_in);
            out_c('\n');
            last_status = 1;
            disp_depth--;
            return 1;
        }
        inlen = s_len(inbuf);
        inpos = 0;
        inon = 1;
    }
    savecap = capon;
    savelen = caplen;
    s_ncpy(savebuf, capbuf, CAPSZ);
    if (has_out) {
        capon = 1;
        caplen = 0;
        capbuf[0] = 0;
    }
    /* function? */
    status = 127;
    handled = 0;
    for (fi = 0; fi < nfunc; fi++) {
        if (fname[fi][0] &&
            s_eq(fname[fi], argv[0])) {
            status = call_function(fi,
                                            argc,
                                            argv);
            handled = 1;
            break;
        }
    }
    if (!handled)
        status = run_builtin(argc, argv, &handled);
    if (!handled) {
        /* external command via PATHRUN -x
           (tash20.c); it refuses with 126 under
           capture/input/redirection (capon/inon
           already reflect has_out/has_in here)
           and PATHRUN itself reports not-found
           with 127, so no message here. */
        status = exec_external(argc, argv);
    }
    if (has_out) {
        char *outdata;
        outdata = outdata_buf;
        s_ncpy(outdata, capbuf, CAPSZ);
        capon = savecap;
        caplen = savelen;
        s_ncpy(capbuf, savebuf, CAPSZ);
        if (write_file(redir_out, outdata,
                       redir_append) < 0) {
            out_s("TASH: cannot create ");
            out_s(redir_out);
            out_c('\n');
            status = 1;
        }
    }
    /* Restore the input state only when this
       command set up its own redirection.
       Without one, consumption of an outer
       compound/pipeline input must persist
       (while read l; do ...; done < file
       would otherwise reread the first line
       forever). */
    if (has_in) {
        inon = saveinon;
        inpos = saveinpos;
        inlen = saveinlen;
        s_ncpy(inbuf, savein, INSZ);
    }
    last_status = status;
    disp_depth--;
    return status;
}
