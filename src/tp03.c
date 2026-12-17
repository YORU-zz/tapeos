#include "tperl.h"
Val *interp(char *s, int len)
{
    SBuf b;
    int i = 0;
    sb_init(&b);
    while (i < len) {
        int c = (unsigned char)s[i];
        if (c == '\\' && i + 1 < len) {
            int d = s[i+1];
            if (interp_mode == 1 &&
                d != '$' && d != '@') {
                sb_ch(&b, '\\');
                sb_ch(&b, d);
                i += 2;
                continue;
            }
            if (interp_mode == 2 && isdig(d)) {
                Val *cv = cap_val(d - '0');
                if (cv) {
                    sb_addn(&b, cv->s, cv->len);
                    vdec(cv);
                }
                i += 2;
                continue;
            }
            if (d == 'n') sb_ch(&b, '\n');
            else if (d == 't') sb_ch(&b, '\t');
            else if (d == 'r') sb_ch(&b, '\r');
            else if (d == 'e') sb_ch(&b, 27);
            else if (d == '0') sb_ch(&b, 0);
            else sb_ch(&b, d);
            i += 2;
            continue;
        }
        if (c == '$' && i + 1 < len &&
            s[i+1] == '@') {
            Sym *sym = sym_get("@");
            if (sym->sv)
                sb_addn(&b, sym->sv->s,
                        sym->sv->len);
            i += 2;
            continue;
        }
        if (c == '$' && i + 1 < len &&
            (s[i+1] == '&' || s[i+1] == '`' ||
             s[i+1] == '\'')) {
            if (cap_s[0] >= 0) {
                if (s[i+1] == '&')
                    sb_addn(&b, cap_base + cap_s[0],
                            cap_e[0] - cap_s[0]);
                else if (s[i+1] == '`')
                    sb_addn(&b, cap_base, cap_s[0]);
                else
                    sb_addn(&b, cap_base + cap_e[0],
                            cap_len - cap_e[0]);
            }
            i += 2;
            continue;
        }
        if ((c == '$' || c == '@') && i + 1 < len &&
            (isalpha_(s[i+1]) || s[i+1] == '{' ||
             s[i+1] == '_' ||
             (c == '$' && isdig(s[i+1])))) {
            char name[24];
            int j = 0;
            i++;
            if (s[i] == '{') {
                i++;
                while (i < len && s[i] != '}' &&
                       j < 23)
                    name[j++] = s[i++];
                if (i < len) i++;
            } else if (isdig(s[i])) {
                Val *cv = s[i] == '0' ?
                    vinc(sym_get("0")->sv) :
                    cap_val(s[i] - '0');
                if (cv) {
                    sb_addn(&b, cv->s, cv->len);
                    vdec(cv);
                }
                i++;
                continue;
            } else {
                while (i < len && j < 23 &&
                       (isalnum_(s[i]) ||
                        (s[i] == ':' &&
                         i + 2 < len &&
                         s[i+1] == ':' &&
                         isalpha_(s[i+2])))) {
                    if (s[i] == ':' && j < 21) {
                        name[j++] = ':';
                        name[j++] = ':';
                        i += 2;
                    } else name[j++] = s[i++];
                }
            }
            name[j] = 0;
            if (c == '$') {
                Sym *sym = var_sym(name);
                if (sym->sv)
                    sb_addn(&b, sym->sv->s,
                            sym->sv->len);
            } else {
                Sym *sym = var_sym(name);
                int k;
                if (sym->av) {
                    for (k = 0; k < sym->av->n; k++) {
                        if (k) sb_ch(&b, ' ');
                        if (sym->av->v[k])
                            sb_addn(&b,
                                sym->av->v[k]->s,
                                sym->av->v[k]->len);
                    }
                }
            }
            continue;
        }
        sb_ch(&b, c);
        i++;
    }
    return sb_val(&b);
}

int rx_emit(int op, int a, int b)
{
    if (rx_n >= RX_MAX) {
        die_msg("Regex too large");
        return rx_n - 1;
    }
    rx_code[rx_n].op = op;
    rx_code[rx_n].a = a;
    rx_code[rx_n].b = b;
    return rx_n++;
}

void class_set(int ci, int c)
{
    rx_class[ci][(c >> 3) & 31] |= 1 << (c & 7);
    if (rx_icase) {
        int d = isalpha_(c) ?
            (c >= 'a' && c <= 'z' ? c - 32 : c + 32)
            : c;
        rx_class[ci][(d >> 3) & 31] |= 1 << (d & 7);
    }
}

int class_test(int ci, int c)
{
    return (rx_class[ci][(c >> 3) & 31] >>
            (c & 7)) & 1;
}

int rx_class_escape(int c, int ci)
{
    /* returns 1 if c is a class escape d/w/s/D/W/S */
    int i, neg = 0;
    if (c == 'D' || c == 'W' || c == 'S') {
        neg = 1;
        c = tolower_(c);
    }
    if (c != 'd' && c != 'w' && c != 's') return 0;
    for (i = 0; i < 256; i++) {
        int m = 0;
        if (c == 'd') m = isdig(i);
        else if (c == 'w') m = isalnum_(i);
        else m = i == ' ' || i == '\t' ||
                 i == '\n' || i == '\r' || i == '\f';
        if (neg) m = !m;
        if (m) class_set(ci, i);
    }
    return 1;
}

int rx_newclass(void)
{
    int i;
    if (rx_nclass >= RX_CLASS_MAX) {
        die_msg("Regex too many classes");
        return 0;
    }
    for (i = 0; i < 32; i++)
        rx_class[rx_nclass][i] = 0;
    return rx_nclass++;
}

int rx_escape_char(int c)
{
    switch (c) {
    case 'n': return '\n';
    case 't': return '\t';
    case 'r': return '\r';
    case 'e': return 27;
    case 'f': return '\f';
    case 'v': return 11;
    case '0': return 0;
    default: return c;
    }
}

