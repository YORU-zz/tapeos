/* trust13.c - format printing. */
#include "trust.h"
void capture_putc(int c);
void capture_val(int v, int debug);
void format_print(int args, int newline,
                         int to_string)
{
    int fmt, arg, i, len;
    char *s;
    if (args < 0) {
        if (newline && !to_string) out_s("\r\n");
        return;
    }
    fmt = eval(args, 0);
    fmt = deref_val(fmt);
    if (vk[fmt] != V_STRLIT && vk[fmt] != V_STRING) {
        /* println!(value) extension */
        print_val(fmt, 0);
        if (newline && !to_string) out_s("\r\n");
        return;
    }
    s = str_chars(fmt, &len);
    arg = nnext[args];
    for (i = 0; i < len; i++) {
        if (s[i] == '{' && i + 1 < len &&
            s[i+1] == '{') {
            if (!to_string) __cc_conout('{');
            else capture_putc('{');
            i++;
            continue;
        }
        if (s[i] == '}' && i + 1 < len &&
            s[i+1] == '}') {
            if (!to_string) __cc_conout('}');
            else capture_putc('}');
            i++;
            continue;
        }
        if (s[i] == '{') {
            int debug, v;
            char nm[32]; int ni;
            debug = 0; ni = 0;
            i++;
            while (i < len && s[i] != '}') {
                if (s[i] == ':' && i + 1 < len &&
                    s[i+1] == '?') {
                    debug = 1; i += 2;
                } else if (s[i] == ':') {
                    while (i < len && s[i] != '}')
                        i++;
                    break;
                } else {
                    if (ni < 31) nm[ni++] = s[i];
                    i++;
                }
            }
            nm[ni] = 0;
            if (ni > 0) {
                int b;
                b = find_binding(intern_name(nm, ni));
                if (b >= 0) {
                    v = eval(newnode(N_VAR,
                        intern_name(nm, ni), 0, 0), 0);
                } else if (arg >= 0) {
                    v = eval(arg, 0);
                    arg = nnext[arg];
                } else {
                    v = unitval();
                }
            } else if (arg >= 0) {
                v = eval(arg, 0);
                arg = nnext[arg];
            } else {
                seterr("error: argument never "
                       "used / missing in "
                       "format string");
                v = unitval();
            }
            if (err) return;
            if (to_string) capture_val(v, debug);
            else print_val(v, debug);
            continue;
        }
        if (!to_string) __cc_conout(s[i] & 255);
        else capture_putc(s[i] & 255);
    }
    if (newline && !to_string) out_s("\r\n");
}
