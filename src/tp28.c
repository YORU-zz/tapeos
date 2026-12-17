#include "tperl.h"
void register_sub(char *name, char *pkg,
                         char *body)
{
    int i;
    char full[40];
    if (scmp(pkg, "main") == 0) {
        sncpy(full, name, 23);
    } else {
        sncpy(full, pkg, 20);
        scpy(full + slen(full), "::");
        scpy(full + slen(full), name);
    }
    for (i = 0; i < nsub; i++) {
        if (scmp(subpool[i].name, full) == 0) {
            subpool[i].body = body;
            sncpy(subpool[i].pkg, pkg, 15);
            return;
        }
    }
    if (nsub >= MAXSUB) {
        die_msg("Too many subroutines");
        return;
    }
    sncpy(subpool[nsub].name, full, 23);
    sncpy(subpool[nsub].pkg, pkg, 15);
    subpool[nsub].body = body;
    nsub++;
}

void exec_stmt_or_block(void)
{
    skip();
    if (*p == '{') {
        p++;
        exec_block();
        if (flow) {
            /* skip rest of block */
            if (*p && *p != '}')
                p = block_end(p);
            else if (*p == '}')
                p++;
        } else {
            expect_ch('}');
        }
    } else {
        exec_stmt();
    }
}

void exec_block(void)
{
    int mark = nscope;
    for (;;) {
        skip();
        if (!*p || *p == '}') break;
        if (flow) break;
        exec_stmt();
        if (flow == 1 || flow == 2 ||
            flow == 3 || flow == 4 ||
            flow == 5 || flow == 6)
            break;
    }
    scope_restore(mark);
}

char *find_modifier(char *start, int *kind)
{
    char *save = p;
    int depth = 0;
    p = start;
    for (;;) {
        int c;
        skip();
        c = (unsigned char)*p;
        if (!c) break;
        if (depth == 0 && (c == ';' || c == '}'))
            break;
        if (c == '\'' || c == '"' || c == '`') {
            int len;
            char *s;
            p++;
            s = read_delimited(c, &len);
            hfree(s);
            continue;
        }
        if (c == '(' || c == '[') depth++;
        else if (c == ')' || c == ']') depth--;
        else if (c == '{') {
            /* block (grep/map/sub/eval): skip */
            p++;
            p = block_end(p);
            continue;
        }
        else if (depth == 0 && isalpha_(c)) {
            char id[24];
            char *idstart = p;
            read_ident(id, 24);
            if (scmp(id, "if") == 0) {
                *kind = 1; p = save; return idstart;
            }
            if (scmp(id, "unless") == 0) {
                *kind = 2; p = save; return idstart;
            }
            if (scmp(id, "while") == 0) {
                *kind = 3; p = save; return idstart;
            }
            if (scmp(id, "until") == 0) {
                *kind = 4; p = save; return idstart;
            }
            if (scmp(id, "for") == 0 ||
                scmp(id, "foreach") == 0) {
                *kind = 5; p = save; return idstart;
            }
            continue;
        }
        p++;
    }
    p = save;
    return 0;
}

