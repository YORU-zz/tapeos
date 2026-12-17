/* cpp05.c - CPP: cpp_main (argument form).
   Roadmap 82 argument convention: runs to
   completion with no interactive input when
   given arguments.  Filter silence: with an
   output file CPP says nothing on success
   (-v asks for a one-line summary); with no
   output file the preprocessed text itself is
   the stdout data and nothing else is printed
   on success.  -V/--version as the first
   argument prints the banner only. */
#include "cpp.h"

/* defined in other TUs */
void con_puts(char *s);
void con_putn(int n);
void con_putu(unsigned int n);
void error(char *msg);
void error_id(char *msg, char *id);
int str_eq(char *a, char *b);
int str_len(char *s);
void str_copy(char *dst, char *src);
void add_macro(char *name, char *body, int nparam);
void undef_macro(char *name);
int preprocess_file(char *name, int depth);
void cpp_reset(void);

static void usage(void)
{
    con_puts("USAGE: CPP [-v] [-DNAME[=VALUE]] "
             "[-UNAME] [-IPREFIX] SRC.C [OUT.I]\r\n");
    con_puts("       CPP -V\r\n");
}

/* -DNAME or -DNAME=VALUE (value defaults to 1).
   Function-like -D is not accepted.  The name
   and value are copied into resident buffers
   before add_macro pools them. */
static int do_define(char *arg)
{
    int i;
    int j;
    i = 0;
    j = 0;
    while (arg[i] && arg[i] != '=') {
        if (j < 63)
            line_buf[j++] = arg[i];
        i++;
    }
    line_buf[j] = 0;
    if (j == 0) {
        error("bad -D");
        return -1;
    }
    if (arg[i] == '=') {
        i++;
        j = 0;
        while (arg[i]) {
            if (j < 255)
                exp_buf[j++] = arg[i];
            i++;
        }
        exp_buf[j] = 0;
    } else {
        str_copy(exp_buf, "1");
    }
    add_macro(line_buf, exp_buf, -1);
    return 0;
}

int cpp_main(int argc, char **argv)
{
    char *inname;
    char *outname;
    int verbose;
    int i;
    int r;
    if (argc >= 1 && (str_eq(argv[0], "-V") ||
        str_eq(argv[0], "--version"))) {
        con_puts("CPP - C PREPROCESSOR\r\n");
        return 0;
    }
    cpp_reset();
    inname = 0;
    outname = 0;
    verbose = 0;
    i = 0;
    while (i < argc) {
        char *a;
        a = argv[i];
        i++;
        if (str_eq(a, "--")) {
            while (i < argc) {
                if (!inname)
                    inname = argv[i];
                else if (!outname)
                    outname = argv[i];
                else {
                    usage();
                    return 1;
                }
                i++;
            }
            break;
        }
        if (a[0] == '-' && a[1] == 'v' && a[2] == 0) {
            verbose = 1;
            continue;
        }
        if (a[0] == '-' && a[1] == 'D') {
            if (a[2]) {
                if (do_define(a + 2) != 0)
                    return 1;
            } else if (i < argc) {
                if (do_define(argv[i]) != 0)
                    return 1;
                i++;
            } else {
                usage();
                return 1;
            }
            continue;
        }
        if (a[0] == '-' && a[1] == 'U') {
            if (a[2])
                undef_macro(a + 2);
            else if (i < argc) {
                undef_macro(argv[i]);
                i++;
            } else {
                usage();
                return 1;
            }
            continue;
        }
        if (a[0] == '-' && a[1] == 'I') {
            char *p;
            if (a[2])
                p = a + 2;
            else if (i < argc)
                p = argv[i++];
            else {
                usage();
                return 1;
            }
            if (cpp_ninc >= CPP_MAXINC ||
                str_len(p) >= 64) {
                error("too many/long -I");
                return 1;
            }
            str_copy(cpp_inc[cpp_ninc], p);
            cpp_ninc++;
            continue;
        }
        if (a[0] == '-' && a[1] == 'o') {
            if (a[2])
                outname = a + 2;
            else if (i < argc)
                outname = argv[i++];
            else {
                usage();
                return 1;
            }
            continue;
        }
        if (a[0] == '-' && a[1] != 0) {
            error_id("unknown option ", a);
            usage();
            return 1;
        }
        if (!inname)
            inname = a;
        else if (!outname)
            outname = a;
        else {
            usage();
            return 1;
        }
    }
    if (!inname) {
        usage();
        return 1;
    }
    if (outname && str_eq(outname, "-"))
        outname = 0;
    if (verbose && !outname) {
        /* stdout carries the data only; a summary
           would corrupt it */
        error("-v needs an output file");
        return 1;
    }
    if (outname && str_eq(inname, outname)) {
        error("input and output are the same file");
        return 1;
    }
    /* Check the input opens before creating the
       output, so a typo does not clobber OUT.I.
       "-" (stdin) cannot be pre-checked. */
    if (!str_eq(inname, "-")) {
        if (pf_read_open(inname) != 0) {
            error_id("cannot open ", inname);
            return 1;
        }
        pf_read_close();
    }
    if (outname) {
        if (pf_write_open(outname) != 0) {
            error_id("cannot write ", outname);
            return 1;
        }
        cpp_out_file = 1;
    }
    r = preprocess_file(inname, 0);
    if (cpp_out_file) {
        if (pf_write_close() != 0 && r == 0) {
            error_id("cannot write ", outname);
            r = -1;
        }
        cpp_out_file = 0;
    }
    if (cpp_out_len > 65535) {
        error("output too big");
        r = -1;
    }
    if (r != 0 || err_count > 0)
        return 1;
    if (verbose) {
        con_puts("CPP: ");
        con_puts(inname);
        con_puts(" -> ");
        con_puts(outname);
        con_puts(" (");
        con_putu(cpp_out_len);
        con_puts(" bytes, ");
        con_putn(nmacro);
        con_puts(" macros)\r\n");
    }
    return 0;
}
