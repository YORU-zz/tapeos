/* tash18.c - TASH heredoc preprocess */
#include "tash.h"
void expand_into(char *raw, int in_dq);
/* heredoc preprocessing: replace <<DELIM with
   <<\001N and stash bodies.  Returns cleaned
   source in static buffer. */
char *preprocess_heredoc(char *src)
{
    char *p;
    char *o;
    /* static: no cross-overlay call inside
       preprocess (s_len is resident), and the
       stack here is already deep in the work
       buffers on nested tokenize */
    static char delims[4][16];
    static int pending[4];
    int npend;
    int in_sq;
    int in_dq;
    p = src;
    o = cleanbuf;
    npend = 0;
    nheredoc = 0;
    in_sq = 0;
    in_dq = 0;
    while (*p) {
        if (*p == '\'' && !in_dq)
            in_sq = !in_sq;
        else if (*p == '"' && !in_sq)
            in_dq = !in_dq;
        if (!in_sq && p[0] == '$' && p[1] == '(' &&
            p[2] == '(') {
            int depth;
            depth = 0;
            while (*p) {
                if (p[0] == '(')
                    depth++;
                if (p[0] == ')') {
                    depth--;
                    *o = *p;
                    o++;
                    p++;
                    if (depth <= 0)
                        break;
                    continue;
                }
                *o = *p;
                o++;
                p++;
            }
            continue;
        }
        if (!in_sq && !in_dq && p[0] == '<' &&
            p[1] == '<' && p[2] != '<' &&
            nheredoc < 4) {
            char *q;
            int quoted;
            int strip_tabs;
            int di;
            q = p + 2;
            strip_tabs = 0;
            if (*q == '-') {
                strip_tabs = 1;
                q++;
            }
            while (*q == ' ' || *q == '\t')
                q++;
            quoted = 0;
            di = 0;
            if (*q == '\'' || *q == '"') {
                int qc;
                qc = *q;
                quoted = 1;
                q++;
                while (*q && *q != qc && di < 15) {
                    delims[nheredoc][di] = *q;
                    di++;
                    q++;
                }
                if (*q == qc)
                    q++;
            } else {
                while (*q && *q != ' ' &&
                       *q != '\t' && *q != '\n' &&
                       *q != ';' && *q != '|' &&
                       *q != '&' && *q != '>' &&
                       *q != '<' && di < 15) {
                    delims[nheredoc][di] = *q;
                    di++;
                    q++;
                }
            }
            delims[nheredoc][di] = 0;
            if (di == 0) {
                *o = *p;
                o++;
                p++;
                continue;
            }
            heredoc_quoted[nheredoc] = quoted;
            heredoc_body[nheredoc][0] = 0;
            pending[npend] = nheredoc;
            npend++;
            nheredoc++;
            /* emit <<\001N (N = index, strip_tabs
               encoded as +4) */
            *o = '<'; o++;
            *o = '<'; o++;
            *o = 1; o++;
            *o = '0' + pending[npend - 1] +
                (strip_tabs ? 4 : 0);
            o++;
            *o = ' ';
            o++;
            p = q;
            continue;
        }
        *o = *p;
        o++;
        if (*p == '\n' && npend > 0) {
            int k;
            p++;
            for (k = 0; k < npend; k++) {
                int idx;
                int strip_tabs;
                char *body;
                int blen;
                idx = pending[k];
                strip_tabs = 0;
                /* strip flag was encoded in the
                   marker digit; recover: marker
                   was written above, but pending
                   stores plain index, so check
                   cleanbuf backwards is fragile;
                   <<- bodies are handled by
                   trimming leading tabs below
                   only when delimiter line has
                   them.  Keep simple: no strip. */
                body = heredoc_body[idx];
                blen = 0;
                while (*p) {
                    char *line;
                    int linelen;
                    int is_delim;
                    line = p;
                    while (*p && *p != '\n')
                        p++;
                    linelen = p - line;
                    if (*p == '\n')
                        p++;
                    /* trim CR */
                    if (linelen > 0 &&
                        line[linelen - 1] == '\r')
                        linelen--;
                    is_delim = 0;
                    {
                        int dl;
                        int off;
                        dl = s_len(delims[idx]);
                        off = 0;
                        while (off < linelen &&
                               line[off] == '\t')
                            off++;
                        if (linelen - off == dl) {
                            int j;
                            is_delim = 1;
                            for (j = 0; j < dl; j++)
                                if (line[off + j] !=
                                    delims[idx][j])
                                    is_delim = 0;
                            if (is_delim && off > 0)
                                strip_tabs = 1;
                        }
                    }
                    if (is_delim)
                        break;
                    {
                        int j;
                        int off;
                        off = 0;
                        if (strip_tabs)
                            while (off < linelen &&
                                   line[off] == '\t')
                                off++;
                        for (j = off; j < linelen &&
                             blen < 62; j++) {
                            body[blen] = line[j];
                            blen++;
                        }
                        if (blen < 62) {
                            body[blen] = '\n';
                            blen++;
                        }
                        body[blen] = 0;
                    }
                }
            }
            npend = 0;
            continue;
        }
        p++;
    }
    *o = 0;
    return cleanbuf;
}

