#include "tperl.h"
void lv_set(Val *v)
{
    switch (lv_kind) {
    case LV_SCALAR:
        vdec(lv_sym->sv);
        lv_sym->sv = vinc(v);
        break;
    case LV_ELEM:
        arr_set(lv_arr, lv_idx, v);
        break;
    case LV_HELEM:
        hash_set(lv_hash, lv_key, v);
        break;
    case LV_DEREF: {
        Val *old = (Val *)(long)lv_ref->num;
        vdec(old);
        lv_ref->num = (long)vinc(v);
        break;
    }
    default:
        die_msg("Can't modify constant item");
        break;
    }
}

char *read_delimited(int close, int *outlen)
{
    SBuf b;
    int depth = 0;
    int open = 0;
    if (close == ')') open = '(';
    else if (close == ']') open = '[';
    else if (close == '}') open = '{';
    else if (close == '>') open = '<';
    sb_init(&b);
    while (*p) {
        int c = (unsigned char)*p;
        if (c == '\\' && p[1]) {
            /* keep escape for later processing,
             * but an escaped delimiter does not
             * close */
            sb_ch(&b, c);
            sb_ch(&b, (unsigned char)p[1]);
            p += 2;
            continue;
        }
        if (open && c == open) depth++;
        if (c == close) {
            if (depth == 0) {
                p++;
                *outlen = b.n;
                return b.s;
            }
            depth--;
        }
        sb_ch(&b, c);
        p++;
    }
    die_msg("Unterminated string");
    *outlen = b.n;
    return b.s;
}

int close_delim(int c)
{
    if (c == '(') return ')';
    if (c == '[') return ']';
    if (c == '{') return '}';
    if (c == '<') return '>';
    return c;
}

Val *single_quote_val(char *s, int len)
{
    SBuf b;
    int i;
    sb_init(&b);
    for (i = 0; i < len; i++) {
        if (s[i] == '\\' && i + 1 < len &&
            (s[i+1] == '\\' || s[i+1] == '\'')) {
            sb_ch(&b, s[i+1]);
            i++;
        } else sb_ch(&b, (unsigned char)s[i]);
    }
    return sb_val(&b);
}

void set_list(Val **vals, int n)
{
    int i;
    if (n > MAXARG) n = MAXARG;
    for (i = 0; i < n; i++) list_res[i] = vals[i];
    list_n = n;
    list_flag = 1;
    vdec(list_scalar);
    list_scalar = vnum(n);
}

Val *list_to_scalar(void)
{
    int i, n = list_n;
    Val *r = list_scalar;
    list_scalar = 0;
    for (i = 0; i < n; i++) vdec(list_res[i]);
    list_flag = 0;
    list_n = 0;
    return r ? r : vnum(n);
}

