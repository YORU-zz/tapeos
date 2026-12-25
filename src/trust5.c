/* trust5.c - Tiny Rust builtins: Option /
 * Result constructors, String::from, Vec::new,
 * methods (clone/len/push/pop/unwrap/...),
 * and macros println! / print! / eprintln! /
 * format! / vec! / assert! / assert_eq! /
 * panic! / dbg!.  Macros are the real Rust
 * surface syntax; expansion is direct here. */
#include "trust.h"

static int name_is(int name, char *s)
{ return s_eq(namebuf[name], s); }
static int first_arg(int args, int move_it)
{
    if (args < 0) return unitval();
    return eval(args, move_it);
}
int builtin_call(int name, int args)
{
    int v, a, b;
    if (name_is(name, "Some")) {
        v = first_arg(args, 1);
        return newval(V_OPTION, make_box(v), 1);
    }
    if (name_is(name, "None"))
        return newval(V_OPTION, 0, 0);
    if (name_is(name, "Ok")) {
        v = first_arg(args, 1);
        return newval(V_RESULT, make_box(v), 1);
    }
    if (name_is(name, "Err")) {
        v = first_arg(args, 1);
        return newval(V_RESULT, make_box(v), 0);
    }
    if (name_is(name, "String::from") ||
        name_is(name, "String::new") ||
        name_is(name, "str::to_string")) {
        if (args < 0) return make_string("", 0);
        v = deref_val(eval(args, 0));
        {
            int len; char *s;
            s = str_chars(v, &len);
            return make_string(s, len);
        }
    }
    if (name_is(name, "Vec::new") ||
        name_is(name, "Vec::with_capacity")) {
        v = newval(V_VEC, 0, 0);
        /* allocate object through vec literal
         * path: reuse clone of empty vec */
        {
            int o;
            o = 0;
            /* make_box gives an object; convert */
            o = make_box(unitval());
            okind[o] = O_VEC; olen[o] = 0;
            otype[o] = -1;
            vx[v] = o;
        }
        return v;
    }
    if (name_is(name, "Box::new"))
        return first_arg(args, 1);
    if (name_is(name, "min") ||
        name_is(name, "std::cmp::min") ||
        name_is(name, "cmp::min")) {
        a = deref_val(eval(args, 0));
        b = deref_val(eval(nnext[args], 0));
        return intval(vx[a] < vx[b] ? vx[a] : vx[b]);
    }
    if (name_is(name, "max") ||
        name_is(name, "std::cmp::max") ||
        name_is(name, "cmp::max")) {
        a = deref_val(eval(args, 0));
        b = deref_val(eval(nnext[args], 0));
        return intval(vx[a] > vx[b] ? vx[a] : vx[b]);
    }
    if (name_is(name, "abs")) {
        v = deref_val(eval(args, 0));
        return intval(vx[v] < 0 ? -vx[v] : vx[v]);
    }
    if (name_is(name, "drop")) {
        eval(args, 1);
        return unitval();
    }
    if (name_is(name, "std::mem::swap") ||
        name_is(name, "mem::swap")) {
        int ra, rb, ta, tb;
        ra = eval(args, 0);
        rb = eval(nnext[args], 0);
        if (vk[ra] != V_REF || vk[rb] != V_REF ||
            !vy[ra] || !vy[rb]) {
            seterr("error: mem::swap needs "
                   "&mut a, &mut b");
            return unitval();
        }
        ta = vx[ra]; tb = vx[rb];
        swap_bindings(ta, tb);
        return unitval();
    }
    if (name_is(name, "std::env::args") ||
        name_is(name, "env::args")) {
        int o, i;
        o = make_box(unitval());
        okind[o] = O_VEC; otype[o] = -1;
        olen[o] = 0;
        for (i = 0; i < nargvals && i < MAXELEM;
             i++) {
            int sv;
            sv = make_string(argstrs[i],
                             s_len(argstrs[i]));
            ekind[o][olen[o]] = vk[sv];
            ex[o][olen[o]] = vx[sv];
            ey[o][olen[o]] = vy[sv];
            olen[o]++;
        }
        return newval(V_VEC, o, 0);
    }
    if (name_is(name, "std::process::exit") ||
        name_is(name, "process::exit")) {
        v = deref_val(eval(args, 0));
        flow_val = v;
        flow = F_RETURN;
        return unitval();
    }
    if (name_is(name, "std::thread::sleep") ||
        name_is(name, "thread::sleep"))
        return unitval();
    return -1;
}
