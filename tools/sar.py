#!/usr/bin/env python3
# sar.py -- host SAR (Small AR): TOSAR 1 object archives.
#
# The host twin of the on-machine SAR command
# (docs/programs/sar.md).  An archive bundles TOSOBJ 1
# object files; TLINK (host and on-machine) pulls only the
# members that define a currently-undefined symbol.
#
# Format (text, like TOSOBJ itself):
#   TOSAR 1
#   MEMBER <name> <size>
#   <size bytes of TOSOBJ 1 text>
#   ...
#   END
# Member names are at most 10 characters (the TOSD file
# name limit) so the on-machine SAR can extract them.
#
# Usage:
#   sar.py r ARCHIVE.A MEMBER.OBJ...   create / replace
#   sar.py t ARCHIVE.A                 list members
#   sar.py x ARCHIVE.A [MEMBER...]     extract
#   sar.py d ARCHIVE.A MEMBER...       delete members
# -v anywhere prints one line per member touched.
# Success is silent otherwise (the file-command rule).

import os
import sys


class SarError(Exception):
    pass


def read_archive(path, missing_ok=False):
    if not os.path.exists(path):
        if missing_ok:
            return []
        raise SarError("%s: no such file" % path)
    data = open(path, "rb").read()
    lines = data.split(b"\n", 1)
    if lines[0].strip() != b"TOSAR 1" or len(lines) < 2:
        raise SarError("%s: not a TOSAR 1 archive" % path)
    rest = lines[1]
    members = []
    while True:
        if rest.startswith(b"END"):
            if rest[3:].strip(b"\r\n"):
                raise SarError("%s: junk after END" % path)
            return members
        head, _sep, rest = rest.partition(b"\n")
        parts = head.strip().split()
        if len(parts) != 3 or parts[0] != b"MEMBER":
            raise SarError("%s: bad member header" % path)
        name = parts[1].decode("utf-8", "replace")
        try:
            size = int(parts[2])
        except ValueError:
            raise SarError("%s: bad member size" % path)
        if size < 0 or size > len(rest):
            raise SarError("%s: member %s truncated"
                           % (path, name))
        body, rest = rest[:size], rest[size:]
        members.append((name, body))


def write_archive(path, members):
    out = [b"TOSAR 1\n"]
    for name, body in members:
        if not body.endswith(b"\n"):
            body += b"\n"
        out.append(("MEMBER %s %d\n"
                    % (name, len(body))).encode())
        out.append(body)
    out.append(b"END\n")
    tmp = path + ".tmp"
    with open(tmp, "wb") as f:
        f.write(b"".join(out))
    os.replace(tmp, path)


def member_name(path):
    name = os.path.basename(path)
    if len(name) > 10:
        raise SarError(
            "%s: member name over 10 characters" % name)
    return name


def main(argv):
    args = [a for a in argv[1:] if a != "-v"]
    verbose = "-v" in argv[1:]
    if len(args) < 2 or args[0] not in ("r", "t", "x", "d"):
        sys.stderr.write(
            "usage: sar.py r|t|x|d [-v] ARCHIVE.A "
            "[MEMBER...]\n")
        return 2
    op, archive, rest = args[0], args[1], args[2:]
    try:
        if op == "t":
            for name, body in read_archive(archive):
                if verbose:
                    print("%s %d" % (name, len(body)))
                else:
                    print(name)
        elif op == "r":
            if not rest:
                raise SarError("r needs member files")
            members = read_archive(archive, missing_ok=True)
            for path in rest:
                name = member_name(path)
                body = open(path, "rb").read()
                if not body.startswith(b"TOSOBJ 1"):
                    raise SarError(
                        "%s: not a TOSOBJ 1 object" % path)
                members = [(n, b) for n, b in members
                           if n != name]
                members.append((name, body))
                if verbose:
                    print("r %s" % name)
            write_archive(archive, members)
        elif op == "x":
            members = read_archive(archive)
            wanted = set(rest)
            done = set()
            for name, body in members:
                if wanted and name not in wanted:
                    continue
                with open(name, "wb") as f:
                    f.write(body)
                done.add(name)
                if verbose:
                    print("x %s" % name)
            missing = wanted - done
            if missing:
                raise SarError("no such member: %s"
                               % ", ".join(sorted(missing)))
        elif op == "d":
            if not rest:
                raise SarError("d needs member names")
            members = read_archive(archive)
            names = {n for n, _b in members}
            missing = set(rest) - names
            if missing:
                raise SarError("no such member: %s"
                               % ", ".join(sorted(missing)))
            members = [(n, b) for n, b in members
                       if n not in set(rest)]
            write_archive(archive, members)
            if verbose:
                for name in rest:
                    print("d %s" % name)
    except SarError as e:
        sys.stderr.write("sar: %s\n" % e)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
