#!/usr/bin/env python3
"""m4expand.py - host expander for the m4 source linker.

The m4 source linker (docs/m4-source-linker.md) splits
assembly libraries into one m4 macro per routine; a
program expands only the USE_<routine> macros it needs,
so unused routines never reach the binary.  The macro
files use a small m4 subset that three expanders agree
on: GNU m4, the on-machine TapeOS M4, and this script
(build.sh must not require a host m4, which is not
installed everywhere; python3 already is).

Supported subset: define, ifdef, include, sinclude,
dnl, changequote, changecom (recorded, comments are not
stripped - assembly comments must survive), user macro
calls with $1..$9 substitution, nested quoting.
Anything else is copied through unchanged, so ordinary
assembly text (labels, strings, ';' comments) passes
through as long as it avoids the active quote strings
and the names of defined macros followed by '('.
"""
import os
import re
import sys

NAME_RE = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")
BUILTINS = {"define", "ifdef", "include", "sinclude",
            "dnl", "changequote", "changecom"}


class Expander:
    def __init__(self):
        self.macros = {}
        self.qopen = "`"
        self.qclose = "'"
        self.depth = 0

    def expand_file(self, path):
        with open(path, encoding="utf-8",
                  errors="surrogateescape") as f:
            return self.expand(f.read(), path)

    def expand(self, text, where="<input>"):
        self.depth += 1
        if self.depth > 200:
            raise SystemExit(f"m4expand: recursion too deep in {where}")
        out = []
        i, n = 0, len(text)
        while i < n:
            if self.qopen and text.startswith(self.qopen, i):
                body, i = self.read_quoted(text, i, where)
                out.append(body)
                continue
            m = NAME_RE.match(text, i)
            if m:
                name = m.group(0)
                j = m.end()
                if name == "dnl" and (j >= n or not text[j].isalnum()):
                    k = text.find("\n", j)
                    i = n if k < 0 else k + 1
                    continue
                if (name in self.macros or name in BUILTINS) \
                        and j < n and text[j] == "(":
                    args, i = self.read_args(text, j, where)
                    out.append(self.call(name, args, where))
                    continue
                out.append(name)
                i = j
                continue
            out.append(text[i])
            i += 1
        self.depth -= 1
        return "".join(out)

    def read_quoted(self, text, i, where):
        """Strip one quote level; return (body, next index)."""
        depth = 1
        j = i + len(self.qopen)
        start = j
        while j < len(text):
            if self.qopen and text.startswith(self.qopen, j):
                depth += 1
                j += len(self.qopen)
            elif self.qclose and text.startswith(self.qclose, j):
                depth -= 1
                if depth == 0:
                    return text[start:j], j + len(self.qclose)
                j += len(self.qclose)
            else:
                j += 1
        raise SystemExit(f"m4expand: unterminated quote in {where}")

    def read_args(self, text, i, where):
        """text[i] == '('.  Return (raw arg list, next index).

        Arguments are split on top-level commas; one quote
        level is stripped from each argument, as in m4.
        """
        args, cur = [], []
        depth = 0
        j = i
        while j < len(text):
            if self.qopen and text.startswith(self.qopen, j):
                body, j = self.read_quoted(text, j, where)
                cur.append(body)
                continue
            c = text[j]
            if c == "(":
                depth += 1
                if depth > 1:
                    cur.append(c)
            elif c == ")":
                depth -= 1
                if depth == 0:
                    args.append("".join(cur).lstrip(" \t"))
                    return args, j + 1
                cur.append(c)
            elif c == "," and depth == 1:
                args.append("".join(cur).lstrip(" \t"))
                cur = []
            else:
                cur.append(c)
            j += 1
        raise SystemExit(f"m4expand: unterminated call in {where}")

    def call(self, name, args, where):
        if name == "define":
            if not args or not NAME_RE.fullmatch(args[0].strip()):
                raise SystemExit(f"m4expand: bad define in {where}")
            self.macros[args[0].strip()] = args[1] if len(args) > 1 else ""
            return ""
        if name == "ifdef":
            branch = ""
            if args and args[0].strip() in self.macros:
                branch = args[1] if len(args) > 1 else ""
            elif len(args) > 2:
                branch = args[2]
            return self.expand(branch, where)
        if name in ("include", "sinclude"):
            path = self.expand(args[0], where).strip() if args else ""
            if not os.path.exists(path):
                if name == "sinclude":
                    return ""
                raise SystemExit(f"m4expand: include not found: {path}")
            return self.expand_file(path)
        if name == "changequote":
            if not args or args[0] == "":
                self.qopen, self.qclose = "`", "'"
            else:
                self.qopen = args[0]
                self.qclose = args[1] if len(args) > 1 else ""
            return ""
        if name == "changecom":
            return ""  # comments pass through; see module doc
        body = self.macros[name]
        for k in range(9, 0, -1):
            body = body.replace(f"${k}",
                                args[k - 1] if k <= len(args) else "")
        return self.expand(body, where)


def main(argv):
    if len(argv) < 2:
        print("usage: m4expand.py FILE...", file=sys.stderr)
        return 2
    ex = Expander()
    for path in argv[1:]:
        sys.stdout.write(ex.expand_file(path))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
