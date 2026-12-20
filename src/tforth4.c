/* tforth4.c - Tiny Forth interpreter + main */
#include "tforth.h"
void interpret(char *text, int len)
{
    char tok[32];
    char name[32];
    inp = text;
    inlen = len;
    inpos = 0;
    while (!err && !byeflag && next_token(tok, 32)) {
        int idx, v, type, addr;
        if (s_eq(tok, "\\")) {
            while (inpos < inlen && inp[inpos] != '\n')
                inpos++;
            continue;
        }
        if (s_eq(tok, "(")) {
            while (inpos < inlen && inp[inpos] != ')')
                inpos++;
            if (inpos < inlen) inpos++;
            continue;
        }
        if (s_eq(tok, ".\"") || s_eq(tok, "S\"")) {
            int isprint, start, n, a;
            isprint = s_eq(tok, ".\"");
            if (inpos < inlen && inp[inpos] == ' ')
                inpos++;
            start = inpos;
            while (inpos < inlen && inp[inpos] != '"')
                inpos++;
            n = inpos - start;
            if (inpos < inlen) inpos++;
            a = here;
            {
                int i;
                for (i = 0; i < n; i++)
                    cstore(a + i, inp[start + i]);
            }
            here = align2(a + n);
            if (state) {
                emit(isprint ? C_STR : C_STRLIT);
                emit(a); emit(n);
            } else if (isprint) {
                int i;
                for (i = 0; i < n; i++)
                    __cc_conout(cfetch(a + i));
            } else { push(a); push(n); }
            continue;
        }
        upper(tok);
        if (s_eq(tok, ":")) {
            if (state) { seterr("nested :"); break; }
            if (!next_token(name, 32)) {
                seterr(": needs name"); break;
            }
            upper(name);
            curdef = add_word(name, 1, ncode);
            state = 1;
            nctl = 0;
            nleave = 0;
            continue;
        }
        if (s_eq(tok, ";")) {
            if (!state) { seterr("; outside :"); break; }
            if (nctl != 0) { seterr("unbalanced control"); break; }
            dlen[curdef] = ncode - darg[curdef];
            state = 0;
            continue;
        }
        if (s_eq(tok, "VARIABLE") || s_eq(tok, "CONSTANT") ||
            s_eq(tok, "CREATE") || s_eq(tok, "VALUE")) {
            int kind, a;
            if (!next_token(name, 32)) {
                seterr("needs name"); break;
            }
            upper(name);
            if (s_eq(tok, "VARIABLE")) {
                a = allot(2); store(a, 0);
                add_word(name, 2, a);
            } else if (s_eq(tok, "CREATE")) {
                a = here;
                add_word(name, 2, a);
            } else if (s_eq(tok, "CONSTANT")) {
                add_word(name, 3, pop());
            } else {
                add_word(name, 4, pop());
            }
            kind = 0; a = kind;
            continue;
        }
        if (s_eq(tok, "TO")) {
            if (!next_token(name, 32)) {
                seterr("TO needs name"); break;
            }
            upper(name);
            idx = find_word(name);
            if (idx < 0 || dkind[idx] != 4) {
                seterr("TO needs VALUE"); break;
            }
            if (state) { emit(C_TO); emit(idx); }
            else darg[idx] = pop();
            continue;
        }
        if (s_eq(tok, "'") || s_eq(tok, "[']")) {
            if (!next_token(name, 32)) {
                seterr("tick needs name"); break;
            }
            upper(name);
            idx = find_word(name);
            if (idx < 0) { seterr("unknown word"); break; }
            if (state && s_eq(tok, "[']")) {
                emit(C_TICKLIT); emit(idx);
            } else if (state) {
                emit(C_LIT); emit(idx);
            } else push(idx);
            continue;
        }
        if (s_eq(tok, "CHAR") || s_eq(tok, "[CHAR]")) {
            if (!next_token(name, 32)) {
                seterr("CHAR needs name"); break;
            }
            if (state && s_eq(tok, "[CHAR]")) {
                emit(C_LIT); emit(name[0] & 255);
            } else push(name[0] & 255);
            continue;
        }
        if (s_eq(tok, "SEE")) {
            if (!next_token(name, 32)) {
                seterr("SEE needs name"); break;
            }
            upper(name);
            do_see(name);
            continue;
        }
        if (s_eq(tok, "INCLUDE")) {
            int n;
            if (!next_token(name, 32)) {
                seterr("INCLUDE needs file"); break;
            }
            n = load_file(name, incbuf, 1024);
            if (n < 0) { seterr("include load error"); break; }
            {
                char *save; int sl, sp;
                save = inp; sl = inlen; sp = inpos;
                interpret(incbuf, n);
                inp = save; inlen = sl; inpos = sp;
            }
            continue;
        }
        if (s_eq(tok, "RECURSE")) {
            need_compile();
            if (!err) emit(curdef);
            continue;
        }
        if (s_eq(tok, "LITERAL")) {
            need_compile();
            if (!err) { emit(C_LIT); emit(pop()); }
            continue;
        }
        if (s_eq(tok, "IF")) {
            need_compile(); emit(C_JZ); emit(0);
            ctl_push(1, ncode - 1); continue;
        }
        if (s_eq(tok, "ELSE")) {
            need_compile();
            if (!ctl_pop(&type, &addr) || type != 1) {
                seterr("ELSE without IF"); break;
            }
            emit(C_JMP); emit(0);
            code[addr] = ncode;
            ctl_push(2, ncode - 1); continue;
        }
        if (s_eq(tok, "THEN")) {
            need_compile();
            if (!ctl_pop(&type, &addr) ||
                (type != 1 && type != 2)) {
                seterr("THEN without IF"); break;
            }
            code[addr] = ncode; continue;
        }
        if (s_eq(tok, "BEGIN")) {
            need_compile(); ctl_push(3, ncode); continue;
        }
        if (s_eq(tok, "UNTIL")) {
            need_compile();
            if (!ctl_pop(&type, &addr) || type != 3) {
                seterr("UNTIL without BEGIN"); break;
            }
            emit(C_JZ); emit(addr); continue;
        }
        if (s_eq(tok, "AGAIN")) {
            need_compile();
            if (!ctl_pop(&type, &addr) || type != 3) {
                seterr("AGAIN without BEGIN"); break;
            }
            emit(C_JMP); emit(addr); continue;
        }
        if (s_eq(tok, "WHILE")) {
            need_compile();
            emit(C_JZ); emit(0);
            ctl_push(4, ncode - 1); continue;
        }
        if (s_eq(tok, "REPEAT")) {
            int waddr;
            need_compile();
            if (!ctl_pop(&type, &waddr) || type != 4) {
                seterr("REPEAT without WHILE"); break;
            }
            if (!ctl_pop(&type, &addr) || type != 3) {
                seterr("REPEAT without BEGIN"); break;
            }
            emit(C_JMP); emit(addr);
            code[waddr] = ncode; continue;
        }
        if (s_eq(tok, "DO") || s_eq(tok, "?DO")) {
            need_compile();
            emit(s_eq(tok, "DO") ? C_DO : C_QDO);
            emit(0);
            loopseq++;
            curloop = loopseq;
            ctl_push(5, ncode - 2);
            ctl_push(9, curloop);
            continue;
        }
        if (s_eq(tok, "LOOP") || s_eq(tok, "+LOOP")) {
            int lid, i;
            need_compile();
            if (!ctl_pop(&type, &lid) || type != 9) {
                seterr("LOOP without DO"); break;
            }
            if (!ctl_pop(&type, &addr) || type != 5) {
                seterr("LOOP without DO"); break;
            }
            emit(s_eq(tok, "LOOP") ? C_LOOP : C_PLOOP);
            emit(addr + 2);
            if (code[addr] == C_QDO)
                code[addr + 1] = ncode;
            for (i = 0; i < nleave; i++)
                if (leaveid[i] == lid)
                    code[leaveaddr[i]] = ncode;
            continue;
        }
        if (s_eq(tok, "LEAVE")) {
            need_compile();
            /* pop loop frame at runtime via
               2R> 2DROP then jump; LEAVE is only
               valid directly in the loop body */
            idx = find_word("2R>");
            emit(idx);
            idx = find_word("2DROP");
            emit(idx);
            emit(C_JMP); emit(0);
            if (nleave < 32) {
                leaveaddr[nleave] = ncode - 1;
                {
                    int k, lid;
                    lid = curloop;
                    for (k = nctl - 1; k >= 0; k--)
                        if (ctltype[k] == 9) {
                            lid = ctladdr[k]; break;
                        }
                    leaveid[nleave] = lid;
                }
                nleave++;
            }
            continue;
        }
        if (s_eq(tok, "CASE")) {
            need_compile(); ctl_push(6, 0); continue;
        }
        if (s_eq(tok, "OF")) {
            need_compile();
            emit(find_word("OVER"));
            emit(find_word("="));
            emit(C_JZ); emit(0);
            emit(find_word("DROP"));
            ctl_push(7, ncode - 2);
            continue;
        }
        if (s_eq(tok, "ENDOF")) {
            need_compile();
            if (!ctl_pop(&type, &addr) || type != 7) {
                seterr("ENDOF without OF"); break;
            }
            emit(C_JMP); emit(0);
            code[addr] = ncode;
            ctl_push(8, ncode - 1);
            continue;
        }
        if (s_eq(tok, "ENDCASE")) {
            need_compile();
            emit(find_word("DROP"));
            while (nctl > 0 && ctltype[nctl - 1] == 8) {
                ctl_pop(&type, &addr);
                code[addr] = ncode;
            }
            if (!ctl_pop(&type, &addr) || type != 6) {
                seterr("ENDCASE without CASE"); break;
            }
            continue;
        }
        idx = find_word(tok);
        if (idx >= 0) {
            if (state) emit(idx);
            else execute_word(idx);
            continue;
        }
        if (parse_number(tok, &v)) {
            if (state) { emit(C_LIT); emit(v); }
            else push(v);
            continue;
        }
        if (tok[0] == '\'' && tok[2] == '\'' && tok[3] == 0) {
            v = tok[1] & 255;
            if (state) { emit(C_LIT); emit(v); }
            else push(v);
            continue;
        }
        out_s("TFORTH: unknown word ");
        out_s(tok);
        out_s("\r\n");
        seterr("unknown word");
        break;
    }
}
