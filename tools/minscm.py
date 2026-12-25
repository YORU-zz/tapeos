#!/usr/bin/env python3
# minscm.py: strip comments/blank space from a Scheme source
# for disk packing (.SHBODY). String literals are kept
# verbatim; a ';' inside a string is not a comment.
import re
import sys

src = open(sys.argv[1]).read()
out = []
for line in src.splitlines():
    r = ""
    instr = False
    esc = False
    for c in line:
        if instr:
            r += c
            if esc:
                esc = False
            elif c == "\\":
                esc = True
            elif c == '"':
                instr = False
        elif c == '"':
            instr = True
            r += c
        elif c == ";":
            break
        else:
            r += c
    if r.strip():
        out.append(r.strip())
s = " ".join(out)
s = re.sub(r" +", " ", s)
s = s.replace(" )", ")").replace("( ", "(")
open(sys.argv[2], "w").write(s + "\n")
print("minscm: %s %d -> %d bytes" % (sys.argv[1], len(src), len(s) + 1))
