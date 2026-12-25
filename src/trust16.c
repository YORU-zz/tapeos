/* trust16.c - macro calls. */
#include "trust.h"
static int name_is(int name, char *s)
{ return s_eq(namebuf[name], s); }
void format_print(int args, int newline,
                  int to_string);
int capture_string(void);
void capture_reset(void);
int macro_call(int name, int args)
{
    int v, a, b;
    if (name_is(name, "println") ||
        name_is(name, "eprintln")) {
        format_print(args, 1, 0);
        return unitval();
    }
    if (name_is(name, "print") ||
        name_is(name, "eprint")) {
        format_print(args, 0, 0);
        return unitval();
    }
    if (name_is(name, "format")) {
        capture_reset();
        format_print(args, 0, 1);
        return capture_string();
    }
    if (name_is(name, "vec")) {
        int o, elem, count;
        o = make_box(unitval());
        okind[o] = O_VEC; otype[o] = -1;
        olen[o] = 0; count = 0;
        elem = args;
        while (elem >= 0 && count < MAXELEM) {
            v = eval(elem, 1);
            ekind[o][count] = vk[v];
            ex[o][count] = vx[v];
            ey[o][count] = vy[v];
            count++;
            elem = nnext[elem];
        }
        olen[o] = count;
        return newval(V_VEC, o, 0);
    }
    if (name_is(name, "assert")) {
        v = eval(args, 0);
        if (!val_truthy(v)) {
            if (nnext[args] >= 0)
                format_print(nnext[args], 1, 0);
            seterr("panic: assertion failed");
        }
        return unitval();
    }
    if (name_is(name, "assert_eq") ||
        name_is(name, "assert_ne")) {
        a = eval(args, 0);
        b = eval(nnext[args], 0);
        if (val_eq(a, b) ==
            name_is(name, "assert_ne")) {
            out_s("assertion failed: ");
            print_val(a, 1);
            out_s(name_is(name, "assert_eq") ?
                  " != " : " == ");
            print_val(b, 1);
            out_s("\r\n");
            seterr("panic: assertion failed");
        }
        return unitval();
    }
    if (name_is(name, "panic") ||
        name_is(name, "todo") ||
        name_is(name, "unimplemented")) {
        if (args >= 0) format_print(args, 1, 0);
        seterr(name_is(name, "todo") ?
               "panic: not yet implemented" :
               "panic: explicit panic");
        return unitval();
    }
    if (name_is(name, "dbg")) {
        v = eval(args, 1);
        out_s("[dbg] ");
        print_val(v, 1);
        out_s("\r\n");
        return v;
    }
    errline = 0;
    err_name("error: cannot find macro ",
             name, " in Tiny Rust");
    return unitval();
}
