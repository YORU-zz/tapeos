#include "tperl.h"
int rx_atom(void)
{
    int c = (unsigned char)*rx_pat;
    int start = rx_n;
    if (c == '(') {
        int grp = 0, save1, save2;
        rx_pat++;
        if (rx_pat[0] == '?' &&
            (rx_pat[1] == '=' || rx_pat[1] == '!')) {
            int neg = rx_pat[1] == '!';
            int look = rx_emit(12, neg, 0);
            rx_pat += 2;
            rx_compile_alt();
            if (*rx_pat == ')') rx_pat++;
            rx_emit(10, 0, 0);
            rx_code[look].b = rx_n;
            return start;
        } else if (rx_pat[0] == '?' &&
                   (isalpha_(rx_pat[1]) ||
                    rx_pat[1] == '-')) {
            int save_i = rx_icase;
            int save_d = rx_dotall;
            int negf = 0;
            rx_pat++;
            while (*rx_pat && *rx_pat != ')' &&
                   *rx_pat != ':') {
                if (*rx_pat == '-') negf = 1;
                else if (*rx_pat == 'i')
                    rx_icase = !negf;
                else if (*rx_pat == 's')
                    rx_dotall = !negf;
                rx_pat++;
            }
            if (*rx_pat == ':') {
                rx_pat++;
                rx_compile_alt();
                if (*rx_pat == ')') rx_pat++;
                rx_icase = save_i;
                rx_dotall = save_d;
            } else if (*rx_pat == ')') {
                rx_pat++;
            }
            return start;
        } else if (rx_pat[0] == '?' && rx_pat[1] == ':') {
            rx_pat += 2;
        } else if (rx_pat[0] == '?' &&
                   rx_pat[1] == 'P' &&
                   rx_pat[2] == '<') {
            while (*rx_pat && *rx_pat != '>') rx_pat++;
            if (*rx_pat) rx_pat++;
            grp = ++rx_groups;
        } else {
            grp = ++rx_groups;
        }
        if (grp > 9) grp = 0;
        save1 = grp ? rx_emit(7, grp * 2, 0) : -1;
        rx_compile_alt();
        if (*rx_pat == ')') rx_pat++;
        else die_msg("Unmatched ( in regex");
        save2 = grp ? rx_emit(7, grp * 2 + 1, 0) : -1;
        (void)save1; (void)save2;
        return start;
    }
    if (c == '[') {
        int ci = rx_newclass();
        int neg = 0, first = 1, i;
        rx_pat++;
        if (*rx_pat == '^') { neg = 1; rx_pat++; }
        while (*rx_pat && (*rx_pat != ']' || first)) {
            int lo;
            first = 0;
            if (rx_pat[0] == '[' &&
                rx_pat[1] == ':') {
                /* [:alpha:] etc */
                char nm[12];
                int j = 0;
                rx_pat += 2;
                while (*rx_pat && *rx_pat != ':' &&
                       j < 11)
                    nm[j++] = *rx_pat++;
                nm[j] = 0;
                if (rx_pat[0] == ':' &&
                    rx_pat[1] == ']')
                    rx_pat += 2;
                for (i = 0; i < 256; i++) {
                    int m = 0;
                    if (scmp(nm, "alpha") == 0)
                        m = isalpha_(i) && i != '_';
                    else if (scmp(nm, "digit") == 0)
                        m = isdig(i);
                    else if (scmp(nm, "alnum") == 0)
                        m = isalnum_(i) && i != '_';
                    else if (scmp(nm, "space") == 0)
                        m = i==' '||i=='\t'||i=='\n'||
                            i=='\r'||i=='\f';
                    else if (scmp(nm, "upper") == 0)
                        m = i >= 'A' && i <= 'Z';
                    else if (scmp(nm, "lower") == 0)
                        m = i >= 'a' && i <= 'z';
                    else if (scmp(nm, "word") == 0)
                        m = isalnum_(i);
                    if (m) class_set(ci, i);
                }
                continue;
            }
            if (*rx_pat == '\\') {
                rx_pat++;
                if (rx_class_escape(
                        (unsigned char)*rx_pat, ci)) {
                    rx_pat++;
                    continue;
                }
                lo = rx_escape_char(
                    (unsigned char)*rx_pat);
                rx_pat++;
            } else {
                lo = (unsigned char)*rx_pat++;
            }
            if (*rx_pat == '-' && rx_pat[1] &&
                rx_pat[1] != ']') {
                int hi;
                rx_pat++;
                if (*rx_pat == '\\') {
                    rx_pat++;
                    hi = rx_escape_char(
                        (unsigned char)*rx_pat);
                    rx_pat++;
                } else hi = (unsigned char)*rx_pat++;
                for (i = lo; i <= hi; i++)
                    class_set(ci, i);
            } else class_set(ci, lo);
        }
        if (*rx_pat == ']') rx_pat++;
        if (neg)
            for (i = 0; i < 32; i++)
                rx_class[ci][i] ^= 0xFF;
        rx_emit(3, ci, 0);
        return start;
    }
    if (c == '.') {
        rx_pat++;
        rx_emit(2, rx_dotall, 0);
        return start;
    }
    if (c == '^') {
        rx_pat++;
        rx_emit(4, 0, 0);
        return start;
    }
    if (c == '$') {
        rx_pat++;
        rx_emit(5, 0, 0);
        return start;
    }
    if (c == '\\') {
        int d;
        rx_pat++;
        d = (unsigned char)*rx_pat;
        if (d == 'b' || d == 'B') {
            rx_pat++;
            rx_emit(6, d == 'B', 0);
            return start;
        }
        if (d == 'A') {
            rx_pat++;
            rx_emit(4, 0, 0);
            return start;
        }
        if (d == 'z' || d == 'Z') {
            rx_pat++;
            rx_emit(5, 0, 0);
            return start;
        }
        if (d >= '1' && d <= '9') {
            rx_pat++;
            rx_emit(11, d - '0', 0);
            return start;
        }
        if (d == 'd' || d == 'w' || d == 's' ||
            d == 'D' || d == 'W' || d == 'S') {
            int ci = rx_newclass();
            rx_class_escape(d, ci);
            rx_pat++;
            rx_emit(3, ci, 0);
            return start;
        }
        if (d == 'Q') {
            rx_pat++;
            while (*rx_pat &&
                   !(rx_pat[0] == '\\' &&
                     rx_pat[1] == 'E')) {
                rx_emit(1, (unsigned char)*rx_pat, rx_icase);
                rx_pat++;
            }
            if (*rx_pat) rx_pat += 2;
            return start;
        }
        rx_pat++;
        rx_emit(1, rx_escape_char(d), rx_icase);
        return start;
    }
    rx_pat++;
    rx_emit(1, c, rx_icase);
    return start;
}

