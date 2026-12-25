/* tash12.c - TASH dollar expansion */
#include "tash.h"
void expand_dollar(char **pp)
{
    char *p;
    char name[16];
    char *val;
    char buf[16];
    int i;
    p = *pp;
    p++; /* skip $ */
    if (*p == '(' && p[1] == '(') {
        /* arithmetic $((expr)) */
        int close;
        char *expr;
        expr = dollar_buf;
        close = find_close(p + 1, '(', ')');
        if (close < 0) {
            *pp = p;
            return;
        }
        /* expr is between (( and )) */
        i = close - 1;
        if (i > 63)
            i = 63;
        {
            int j;
            for (j = 0; j < i; j++)
                expr[j] = p[2 + j];
            expr[i] = 0;
        }
        itoa_(arith_eval(expr), buf);
        exp_puts(buf);
        *pp = p + 1 + close + 2;
        return;
    }
    if (*p == '(') {
        /* command substitution $(...) */
        int close;
        char *cmd;
        cmd = dollar_buf;
        close = find_close(p, '(', ')');
        if (close < 0) {
            *pp = p;
            return;
        }
        i = close - 1;
        if (i > 63)
            i = 63;
        {
            int j;
            for (j = 0; j < i; j++)
                cmd[j] = p[1 + j];
            cmd[i] = 0;
        }
        {
            int savecap;
            int savelen;
            char savebuf[CAPSZ];
            savecap = capon;
            savelen = caplen;
            s_ncpy(savebuf, capbuf, CAPSZ);
            capon = 1;
            caplen = 0;
            capbuf[0] = 0;
            exec_subshell_str(cmd);
            while (caplen > 0 &&
                   capbuf[caplen - 1] == '\n') {
                caplen--;
                capbuf[caplen] = 0;
            }
            exp_puts(capbuf);
            capon = savecap;
            caplen = savelen;
            s_ncpy(capbuf, savebuf, CAPSZ);
        }
        *pp = p + close + 1;
        return;
    }
    if (*p == '{') {
        int close;
        char *inner;
        inner = dollar_buf;
        char *q;
        char *op;
        int oplen;
        int islen;
        close = find_close(p, '{', '}');
        if (close < 0) {
            *pp = p;
            return;
        }
        i = close - 1;
        if (i > 63)
            i = 63;
        {
            int j;
            for (j = 0; j < i; j++)
                inner[j] = p[1 + j];
            inner[i] = 0;
        }
        *pp = p + close + 1;
        q = inner;
        islen = 0;
        if (*q == '#' && is_name_start(q[1] & 255)) {
            islen = 1;
            q++;
        }
        i = 0;
        if (is_digit(*q & 255) || *q == '?' ||
            *q == '#' || *q == '@' || *q == '*' ||
            *q == '$' || *q == '0') {
            name[i] = *q;
            i++;
            q++;
        } else {
            while (is_name_char(*q & 255) &&
                   i < 15) {
                name[i] = *q;
                i++;
                q++;
            }
        }
        name[i] = 0;
        op = q;
        oplen = 0;
        if (op[0] == ':' &&
            (op[1] == '-' || op[1] == '=' ||
             op[1] == '?' || op[1] == '+'))
            oplen = 2;
        else if (op[0] == '-' || op[0] == '=' ||
                 op[0] == '?' || op[0] == '+')
            oplen = 1;
        /* resolve value */
        val = NULL;
        if (name[0] == '?') {
            itoa_(last_status, buf);
            val = buf;
        } else if (name[0] == '#') {
            itoa_(npos, buf);
            val = buf;
        } else if (name[0] == '$') {
            val = "1";
        } else if (is_digit(name[0] & 255)) {
            int idx;
            idx = name[0] - '0';
            if (idx == 0)
                val = posname;
            else if (idx <= npos)
                val = posargs[idx - 1];
        } else if (name[0] == '@' ||
                   name[0] == '*') {
            /* joined; splitting approximates $@ */
            int j;
            for (j = 0; j < npos; j++) {
                if (j)
                    exp_putc(' ');
                exp_puts(posargs[j]);
            }
            return;
        } else
            val = get_var(name);
        if (islen) {
            itoa_(val ? s_len(val) : 0, buf);
            exp_puts(buf);
            return;
        }
        if (oplen == 0) {
            if (val)
                exp_puts(val);
            else if (nounset) {
                errflag = 1;
                s_cpy(errmsg, "unbound variable");
            }
            return;
        }
        {
            int isset;
            int nonempty;
            char *word;
            word = dollar_word;
            char *expanded;
            expanded = dollar_expanded;
            int savelen2;
            isset = val != NULL;
            nonempty = isset && val[0];
            s_ncpy(word, op + oplen, 64);
            /* expand default word */
            savelen2 = explen;
            {
                char *saveexp;
                saveexp = dollar_saveexp;
                s_ncpy(saveexp, expbuf, 64);
                explen = 0;
                expbuf[0] = 0;
                expand_into(word, 0);
                s_ncpy(expanded, expbuf, 64);
                s_ncpy(expbuf, saveexp, 64);
                explen = savelen2;
            }
            if (op[oplen - 1] == '-') {
                if (oplen == 2 ? nonempty : isset)
                    exp_puts(val);
                else
                    exp_puts(expanded);
            } else if (op[oplen - 1] == '=') {
                if (oplen == 2 ? nonempty : isset)
                    exp_puts(val);
                else {
                    set_var(name, expanded);
                    exp_puts(expanded);
                }
            } else if (op[oplen - 1] == '+') {
                if (oplen == 2 ? nonempty : isset)
                    exp_puts(expanded);
            } else if (op[oplen - 1] == '?') {
                if (oplen == 2 ? nonempty : isset)
                    exp_puts(val);
                else {
                    errflag = 1;
                    s_cpy(errmsg, "parameter unset");
                    out_s("TASH: ");
                    out_s(name);
                    out_s(": ");
                    out_s(expanded[0] ? expanded :
                          "parameter unset");
                    out_s("\n");
                }
            }
        }
        return;
    }
    if (*p == '?' || *p == '#' || *p == '$') {
        if (*p == '?')
            itoa_(last_status, buf);
        else if (*p == '#')
            itoa_(npos, buf);
        else
            s_cpy(buf, "1");
        exp_puts(buf);
        *pp = p + 1;
        return;
    }
    if (*p == '@' || *p == '*') {
        int j;
        for (j = 0; j < npos; j++) {
            if (j)
                exp_putc(' ');
            exp_puts(posargs[j]);
        }
        *pp = p + 1;
        return;
    }
    if (is_digit(*p & 255)) {
        int idx;
        idx = *p - '0';
        if (idx == 0)
            exp_puts(posname);
        else if (idx <= npos)
            exp_puts(posargs[idx - 1]);
        *pp = p + 1;
        return;
    }
    if (is_name_start(*p & 255)) {
        i = 0;
        while (is_name_char(*p & 255) && i < 15) {
            name[i] = *p;
            i++;
            p++;
        }
        name[i] = 0;
        val = get_var(name);
        if (val)
            exp_puts(val);
        else if (nounset) {
            errflag = 1;
            s_cpy(errmsg, "unbound variable");
        }
        *pp = p;
        return;
    }
    exp_putc('$');
    *pp = p;
}
