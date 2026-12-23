#!/usr/bin/env python3
"""split_newasm.py -- split src/newasm.z80 into TOSOBJ modules that the
on-machine NEWASM itself can assemble (pool 4352 B) and TLINK can link
(<=12 modules, <=320 PUB/ABS, <=256 symbols/module) back into a
functionally equivalent NEWASM at BASE 4000.

Pipeline:
  1. Inline `include "src/arglib.inc"`.
  2. Resolve pasmo IF/ELSE/ENDIF for the X1 build (nothing DEFINED).
  3. Evaluate every EQU (all are absolute numeric constants in this
     source; asserted) and expand uses to numeric literals, dropping
     the EQU lines.  This saves ~40 symbols per module that would
     otherwise be re-declared everywhere.
  4. Drop ORG/END.  Partition the remaining lines into contiguous
     segments (original order preserved, so fall-through across a
     boundary still works after TLINK packs the modules back to back)
     at label-definition lines, chosen by DP to keep each segment's
     symbol arena (sum(len(name)+7) over defined+referenced names)
     and symbol count under the caps while minimising cross-boundary
     JR/DJNZ conversions and cross references.
  5. Per module: emit TOSOBJ + EXT (referenced, defined elsewhere) +
     PUB (defined here, referenced elsewhere) + body + END.
     Cross-module JR cc,label -> JP cc,label (+1 B, flags identical);
     cross-module DJNZ -> DJNZ to an inline stub that JPs to the
     target (+5 B, flags/stack identical; DEC B/JP NZ would clobber
     flags).  Expressions with two label references (label-label)
     are audited and their lines are pinned into one segment.
"""
import argparse, json, os, re, sys
from collections import defaultdict

IDENT = re.compile(r'[A-Za-z_][A-Za-z0-9_]*')
REGS = set('a b c d e h l af bc de hl sp ix iy ixh ixl iyh iyl i r '
           'nz z nc po pe p m'.split())
# note: 'c' is both carry condition and register; no label is named
# any of these (asserted in main).

def strip_comment(line):
    """Return (code, comment) splitting at ';' outside quotes."""
    q = None
    for i, ch in enumerate(line):
        if q:
            if ch == q:
                q = None
        elif ch in '"\'':
            q = ch
        elif ch == ';':
            return line[:i], line[i:]
    return line, ''

def code_spans(code):
    """Yield (is_string, text) spans of a code fragment."""
    i, n = 0, len(code)
    while i < n:
        if code[i] in '"\'':
            q = code[i]; j = i + 1
            while j < n and code[j] != q:
                j += 1
            yield True, code[i:j + 1]; i = j + 1
        else:
            j = i
            while j < n and code[j] not in '"\'':
                j += 1
            yield False, code[i:j]; i = j

NUMTOK = re.compile(r'(?<![A-Za-z0-9_])(?:0[xX][0-9a-fA-F]+|'
                    r'[0-9][0-9a-fA-F]*[hH]|[01]+[bB]|[0-9]+)'
                    r'(?![A-Za-z0-9_])')

def idents_in(code):
    out = []
    for is_str, span in code_spans(code):
        if not is_str:
            out += IDENT.findall(NUMTOK.sub(' ', span))
    return out

def subst_idents(code, mapping):
    out = []
    for is_str, span in code_spans(code):
        if is_str:
            out.append(span)
        else:
            parts = NUMTOK.split(span)
            # NUMTOK has no groups: split alternates text/number
            # only if it matched; rebuild via finditer instead
            rebuilt, last = [], 0
            for nm in NUMTOK.finditer(span):
                rebuilt.append(IDENT.sub(
                    lambda m: mapping.get(m.group(0), m.group(0)),
                    span[last:nm.start()]))
                rebuilt.append(nm.group(0))
                last = nm.end()
            rebuilt.append(IDENT.sub(
                lambda m: mapping.get(m.group(0), m.group(0)),
                span[last:]))
            out.append(''.join(rebuilt))
    return ''.join(out)

# ---- numeric expression evaluation for EQU values -------------------
NUM = re.compile(r'^(0[xX][0-9a-fA-F]+|[0-9][0-9a-fA-F]*[hH]|'
                 r'[01]+[bB]|[0-9]+)$')
def num_value(tok):
    t = tok.lower()
    if t.startswith('0x'):
        return int(t, 16)
    if t.endswith('h'):
        return int(t[:-1], 16)
    if t.endswith('b') and set(t[:-1]) <= set('01'):
        return int(t[:-1], 2)
    return int(t, 10)

def eval_expr(expr, env):
    """Evaluate + - * / % ( ) over numbers and known EQU names."""
    toks = re.findall(r'0[xX][0-9a-fA-F]+|[0-9][0-9a-fA-F]*[hH]|'
                      r'[01]+[bB]|[0-9]+|[A-Za-z_][A-Za-z0-9_]*|'
                      r'[+\-*/%()]', expr)
    if ''.join(toks).replace(' ', '') != expr.replace(' ', ''):
        raise ValueError('unparsed EQU expr %r' % expr)
    pos = [0]
    def peek():
        return toks[pos[0]] if pos[0] < len(toks) else None
    def eat(t=None):
        v = peek()
        if t and v != t:
            raise ValueError('expected %s in %r' % (t, expr))
        pos[0] += 1
        return v
    def parse_e():
        v = parse_t()
        while peek() in ('+', '-'):
            op = eat(); w = parse_t()
            v = v + w if op == '+' else v - w
        return v
    def parse_t():
        v = parse_f()
        while peek() in ('*', '/', '%'):
            op = eat(); w = parse_f()
            v = v * w if op == '*' else v // w if op == '/' else v % w
        return v
    def parse_f():
        t = eat()
        if t == '(':
            v = parse_e(); eat(')'); return v
        if t == '-':
            return -parse_f()
        if t == '+':
            return parse_f()
        if NUM.match(t):
            return num_value(t)
        if t in env:
            return env[t]
        raise ValueError('unknown name %s in EQU expr %r' % (t, expr))
    v = parse_e()
    if pos[0] != len(toks):
        raise ValueError('trailing junk in EQU expr %r' % expr)
    return v

# ---- flattening ------------------------------------------------------
def flatten(src_path, root):
    """Inline includes, resolve IF for X1 (no DEFINED symbols)."""
    out = []          # (origin, text)
    defined = set()   # EQU names seen (for IF DEFINED tests)
    def emit_file(path, origin):
        stack = []    # (parent_active, branch_taken, active)
        active = True
        with open(path, encoding='utf-8') as fh:
            for raw in fh:
                line = raw.rstrip('\n')
                code, _ = strip_comment(line)
                s = code.strip()
                m = re.match(r'(?i)IF\s+(NOT\s+)?DEFINED\s+(\w+)$', s)
                if m:
                    cond = (m.group(2) in defined) != bool(m.group(1))
                    stack.append((active, cond, active and cond))
                    active = active and cond
                    continue
                if re.match(r'(?i)ELSE$', s):
                    parent, taken, _ = stack[-1]
                    active = parent and not taken
                    stack[-1] = (parent, True, active)
                    continue
                if re.match(r'(?i)ENDIF$', s):
                    active = stack.pop()[0]
                    continue
                if not active:
                    continue
                m = re.match(r'(?i)include\s+"([^"]+)"$', s)
                if m:
                    emit_file(os.path.join(root, m.group(1)),
                              m.group(1))
                    continue
                m = re.match(r'([A-Za-z_]\w*)\s+(?i:equ)\s+', code)
                if m:
                    defined.add(m.group(1))
                out.append((origin, line))
        assert not stack, 'unterminated IF in %s' % path
    emit_file(src_path, os.path.basename(src_path))
    return out

def expand_equ(lines):
    """Evaluate EQU constants, drop their lines, expand uses."""
    env = {}
    kept = []
    for origin, line in lines:
        code, comment = strip_comment(line)
        m = re.match(r'^([A-Za-z_]\w*)\s+(?i:equ)\s+(.*)$', code.strip())
        if m:
            name, expr = m.group(1), m.group(2).strip()
            assert name not in env, 'duplicate EQU %s' % name
            env[name] = eval_expr(expr, env)
            continue
        kept.append((origin, line))
    mapping = {k: ('0%04xh' % (v & 0xFFFF)) if v >= 0x100 or v < 0
               else str(v) for k, v in env.items()}
    # negative / >=64K values do not occur; assert to stay honest
    assert all(0 <= v <= 0xFFFF for v in env.values()), env
    out = []
    for origin, line in kept:
        code, comment = strip_comment(line)
        code = subst_idents(code, mapping)
        out.append((origin, code + comment))
    return out, env

# ---- line analysis ---------------------------------------------------
class Line:
    __slots__ = ('origin', 'text', 'code', 'label', 'mnem', 'refs',
                 'jr_target', 'jr_kind')
    def __init__(self, origin, text):
        self.origin, self.text = origin, text
        self.code, _ = strip_comment(text)
        self.label = None
        self.mnem = None
        self.refs = []
        self.jr_target = None   # label name for JR/DJNZ lines
        self.jr_kind = None
        s = self.code.strip()
        m = re.match(r'^([A-Za-z_]\w*):\s*(.*)$', self.code)
        rest = s
        if m:
            self.label = m.group(1)
            rest = m.group(2).strip()
        if rest:
            parts = rest.split(None, 1)
            self.mnem = parts[0].lower()
            operand = parts[1] if len(parts) > 1 else ''
            self.refs = [t for t in idents_in(operand)
                         if t.lower() not in REGS]
            if self.mnem in ('jr', 'djnz'):
                tgt = operand.split(',')[-1].strip()
                assert IDENT.fullmatch(tgt), (text, tgt)
                self.jr_target = tgt
                self.jr_kind = self.mnem

def analyse(lines):
    ls = [Line(o, t) for o, t in lines]
    # drop org/end directives (TOSOBJ: no ORG; END re-emitted)
    ls = [l for l in ls if l.mnem not in ('org', 'end')]
    defined = {}
    for i, l in enumerate(ls):
        if l.label:
            assert l.label not in defined, 'dup label %s' % l.label
            assert l.label.lower() not in REGS, l.label
            defined[l.label] = i
    undef = sorted({r for l in ls for r in l.refs if r not in defined})
    assert not undef, 'undefined refs after EQU expansion: %s' % undef
    return ls, defined

def expression_audit(ls, defined):
    """Classify operand expressions touching labels; return pins:
    pairs of line indexes that must stay in one segment."""
    pins = []
    forms = defaultdict(int)
    for i, l in enumerate(ls):
        if not l.mnem or l.mnem in ('jr', 'djnz'):
            continue
        code = l.code
        if l.label:
            code = code.split(':', 1)[1]
        operand = code.strip().split(None, 1)
        operand = operand[1] if len(operand) > 1 else ''
        # split top-level commas outside strings/parens
        parts, depth, cur, q = [], 0, '', None
        for ch in operand:
            if q:
                cur += ch
                if ch == q: q = None
            elif ch in '"\'':
                q = ch; cur += ch
            elif ch == '(':
                depth += 1; cur += ch
            elif ch == ')':
                depth -= 1; cur += ch
            elif ch == ',' and depth == 0:
                parts.append(cur); cur = ''
            else:
                cur += ch
        parts.append(cur)
        for part in parts:
            labs = [t for t in idents_in(part) if t in defined]
            if not labs:
                continue
            p = part.strip()
            if len(labs) >= 2:
                forms['multi-label: ' + p] += 1
                for lab in labs:
                    pins.append((i, defined[lab]))
            elif re.search(r'/\s*256\b', p):
                forms['label/256 (H8)'] += 1
            elif re.search(r'%\s*256\b', p):
                forms['label%256 (L8)'] += 1
            elif re.search(r'[*%]', p) or re.search(r'/(?!\s*256\b)', p):
                forms['label with */%// other: ' + p] += 1
                pins.append((i, defined[labs[0]]))
            elif re.match(r'^-\s*[A-Za-z_]', p):
                forms['-label: ' + p] += 1
                pins.append((i, defined[labs[0]]))
            elif re.search(r'[A-Za-z_]\w*\s*[+-]', p) or \
                    re.search(r'[+-]\s*[A-Za-z_]', p):
                forms['label+-addend / addend+label'] += 1
            else:
                forms['plain label'] += 1
    return forms, pins

# ---- partition -------------------------------------------------------
def segment_stats(ls, a, b):
    names = set()
    for l in ls[a:b]:
        if l.label:
            names.add(l.label)
        names.update(l.refs)
    return names, sum(len(n) + 7 for n in names)

def partition(ls, defined, pins, nmod, arena_cap, sym_cap,
              w_jr=40, w_djnz=200, w_crossref=1):
    n = len(ls)
    # candidate boundaries: label lines (and 0, n)
    cand = [0] + [i for i, l in enumerate(ls) if l.label and i > 0] + [n]
    cand = sorted(set(cand))
    # forbidden boundary positions from pins (boundary strictly
    # between the two pinned lines, in either order)
    forbidden = set()
    for i, j in pins:
        lo, hi = min(i, j), max(i, j)
        for b in cand:
            if lo < b <= hi:
                forbidden.add(b)
    # prefix sets are too big; precompute per-candidate-pair stats
    # with incremental sweep from each candidate start.
    # JR crossing cost of a boundary b: JR lines whose target is on
    # the other side of b.
    jr_cross = defaultdict(int)
    for i, l in enumerate(ls):
        if l.jr_target:
            j = defined[l.jr_target]
            lo, hi = min(i, j), max(i, j)
            w = w_jr if l.jr_kind == 'jr' else w_djnz
            for b in cand:
                if lo < b <= hi:
                    jr_cross[b] += w
    # cross-ref cost of boundary b: distinct labels referenced from
    # one side and defined on the other (PUB pressure proxy)
    xref = defaultdict(int)
    ref_lines = defaultdict(list)
    for i, l in enumerate(ls):
        for r in set(l.refs):
            ref_lines[r].append(i)
    for name, idxs in ref_lines.items():
        j = defined[name]
        for b in cand:
            if any((i < b) != (j < b) for i in idxs):
                xref[b] += w_crossref
    # DP over candidates
    INF = float('inf')
    # stats cache (a,b) -> (arena, nsym) or None if over cap;
    # computed lazily with early exit
    # Precompute feasible (a,b) stats by expanding from each
    # candidate start; arena/symbol counts grow monotonically with
    # b, so expansion stops at the first cap violation.
    cand_set = set(cand)
    code_prefix = [0]
    for l in ls:
        code_prefix.append(code_prefix[-1] + (1 if l.mnem or l.label
                                              else 0))
    cache = {}
    for a in cand:
        if a == n:
            continue
        names = set()
        arena = 0
        for i in range(a, n):
            l = ls[i]
            new = ([l.label] if l.label else []) + l.refs
            for nm in new:
                if nm not in names:
                    names.add(nm)
                    arena += len(nm) + 7
            if arena > arena_cap or len(names) > sym_cap:
                break
            if (i + 1) in cand_set and \
                    code_prefix[i + 1] - code_prefix[a] >= 80:
                cache[(a, i + 1)] = (arena, len(names))
    def stats(a, b):
        return cache.get((a, b))
    # dp[k][ci] = (cost, prev_ci)
    dp = [{0: (0, None)}]
    for k in range(1, nmod + 1):
        cur = {}
        for ci, b in enumerate(cand):
            if b == 0 or (b in forbidden and b != n):
                continue
            if k < nmod and b == n:
                continue
            if k == nmod and b != n:
                continue
            best = (INF, None)
            for ai, a in enumerate(cand[:ci]):
                if ai not in dp[k - 1]:
                    continue
                if stats(a, b) is None:
                    continue
                arena, nsym = stats(a, b)
                # balance term: prefer arena near cap*0.75;
                # quadratic so tiny/empty segments lose
                bal = ((arena - arena_cap * 0.75) / 100.0) ** 2
                cost = dp[k - 1][ai][0] + bal + \
                    (jr_cross[b] + xref[b] if b != n else 0)
                if cost < best[0]:
                    best = (cost, ai)
            if best[1] is not None:
                cur[ci] = best
        dp.append(cur)
        if not cur:
            return None
    ci = cand.index(n)
    if ci not in dp[nmod]:
        return None
    bounds = []
    for k in range(nmod, 0, -1):
        bounds.append(cand[ci])
        ci = dp[k][ci][1]
    bounds.append(0)
    return sorted(bounds)

def exact_metrics(ls, defined, bounds):
    mods = []
    seg_of_line = {}
    for mi in range(len(bounds) - 1):
        for i in range(bounds[mi], bounds[mi + 1]):
            seg_of_line[i] = mi
    pub = set()
    jr_conv = djnz_conv = 0
    for i, l in enumerate(ls):
        for r in set(l.refs):
            if seg_of_line[defined[r]] != seg_of_line[i]:
                pub.add(r)
        if l.jr_target and \
                seg_of_line[defined[l.jr_target]] != seg_of_line[i]:
            if l.jr_kind == 'jr':
                jr_conv += 1
            else:
                djnz_conv += 1
    for mi in range(len(bounds) - 1):
        a, b = bounds[mi], bounds[mi + 1]
        names, arena = segment_stats(ls, a, b)
        ext = sorted({r for l in ls[a:b] for r in l.refs
                      if seg_of_line[defined[r]] != mi})
        pub_here = sorted({l.label for l in ls[a:b] if l.label} & pub)
        mods.append(dict(index=mi, start_line=a, end_line=b,
                         first_label=next((l.label for l in ls[a:b]
                                           if l.label), None),
                         symbols=len(names), arena=arena,
                         ext=ext, pub=pub_here))
    return dict(modules=mods, pub_total=len(pub), jr_conv=jr_conv,
                djnz_conv=djnz_conv,
                growth=jr_conv + 5 * djnz_conv)

# ---- emission --------------------------------------------------------
def emit(ls, defined, bounds, outdir, prefix='NASM'):
    seg_of_line = {}
    for mi in range(len(bounds) - 1):
        for i in range(bounds[mi], bounds[mi + 1]):
            seg_of_line[i] = mi
    metrics = exact_metrics(ls, defined, bounds)
    os.makedirs(outdir, exist_ok=True)
    files = []
    for mi, mod in enumerate(metrics['modules']):
        a, b = bounds[mi], bounds[mi + 1]
        name = '%s%02d' % (prefix, mi)
        lines = ['; %s: NEWASM self-build module %d/%d '
                 '(generated by split_newasm.py; do not edit)'
                 % (name, mi + 1, len(bounds) - 1),
                 '        TOSOBJ']
        for directive, names in (('EXT', mod['ext']),
                                 ('PUB', mod['pub'])):
            for i in range(0, len(names), 6):
                lines.append('        %s %s' % (
                    directive, ','.join(names[i:i + 6])))
        stub = 0
        for i in range(a, b):
            l = ls[i]
            if l.jr_target and \
                    seg_of_line[defined[l.jr_target]] != mi:
                code, comment = strip_comment(l.text)
                if l.jr_kind == 'jr':
                    code = re.sub(r'(?i)\bjr\b', 'jp', code, count=1)
                    lines.append(code + comment +
                                 ' ; was JR (cross-module)')
                else:
                    stub += 1
                    sname = 'nasmx%02d_%d' % (mi, stub)
                    code = re.sub(re.escape(l.jr_target), sname, code)
                    lines.append(code + comment +
                                 ' ; was DJNZ cross-module')
                    lines.append('        jp      nasmx%02d_%dd'
                                 % (mi, stub))
                    lines.append('%s:' % sname)
                    lines.append('        jp      %s' % l.jr_target)
                    lines.append('nasmx%02d_%dd:' % (mi, stub))
            else:
                lines.append(l.text.rstrip())
        lines.append('        END')
        path = os.path.join(outdir, name + '.ASM')
        with open(path, 'w', encoding='utf-8') as fh:
            fh.write('\n'.join(lines) + '\n')
        files.append(path)
        mod['file'] = path
        mod['name'] = name
    return metrics, files

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--root', default=os.path.dirname(
        os.path.dirname(os.path.abspath(__file__))))
    ap.add_argument('--outdir', default=os.path.join(
        os.path.dirname(os.path.abspath(__file__)), 'modules'))
    ap.add_argument('--modules', type=int, default=0,
                    help='0 = search 5..10 for best fit')
    ap.add_argument('--arena-cap', type=int, default=4000)
    ap.add_argument('--sym-cap', type=int, default=245)
    ap.add_argument('--flat-out', default=None,
                    help='also write flattened single-file source '
                         '(org 4000) for pasmo byte-identity check')
    args = ap.parse_args()

    lines = flatten(os.path.join(args.root, 'src/newasm.z80'),
                    args.root)
    lines, env = expand_equ(lines)
    ls, defined = analyse(lines)
    forms, pins = expression_audit(ls, defined)
    print('flattened lines %d, labels %d, EQU expanded %d'
          % (len(ls), len(defined), len(env)))
    print('expression forms:')
    for k, v in sorted(forms.items(), key=lambda kv: -kv[1]):
        print('  %5d  %s' % (v, k))
    print('pinned line pairs: %d' % len(pins))

    if args.flat_out:
        with open(args.flat_out, 'w', encoding='utf-8') as fh:
            fh.write('        org     04000h\n')
            for l in ls:
                fh.write(l.text.rstrip() + '\n')
            fh.write('        end\n')

    tries = [args.modules] if args.modules else range(5, 11)
    best = None
    for nmod in tries:
        bounds = partition(ls, defined, pins, nmod,
                           args.arena_cap, args.sym_cap)
        if not bounds:
            print('%d modules: no partition under caps' % nmod)
            continue
        m = exact_metrics(ls, defined, bounds)
        print('%d modules: PUB %d, JR->JP %d, DJNZ stub %d, '
              'growth +%d B, max arena %d, max symbols %d'
              % (nmod, m['pub_total'], m['jr_conv'], m['djnz_conv'],
                 m['growth'],
                 max(x['arena'] for x in m['modules']),
                 max(x['symbols'] for x in m['modules'])))
        score = (m['pub_total'] > 320, m['growth'] > 40,
                 m['growth'] * 4 + m['pub_total'] + nmod * 10)
        if best is None or score < best[0]:
            best = (score, nmod, bounds)
    assert best, 'no feasible partition'
    _, nmod, bounds = best
    print('chosen: %d modules, bounds %s' % (nmod, bounds))
    metrics, files = emit(ls, defined, bounds, args.outdir)
    for mod in metrics['modules']:
        print('  %s lines %d-%d first=%s symbols=%d arena=%d '
              'EXT=%d PUB=%d' % (mod['name'], mod['start_line'],
              mod['end_line'], mod['first_label'], mod['symbols'],
              mod['arena'], len(mod['ext']), len(mod['pub'])))
    print('PUB total %d (cap 320), growth +%d B (frame slack 45 B)'
          % (metrics['pub_total'], metrics['growth']))
    report = dict(nmod=nmod, bounds=bounds,
                  pub_total=metrics['pub_total'],
                  jr_conv=metrics['jr_conv'],
                  djnz_conv=metrics['djnz_conv'],
                  growth=metrics['growth'],
                  equ_expanded=len(env),
                  labels=len(defined),
                  forms={k: v for k, v in forms.items()},
                  modules=[{k: v for k, v in mod.items()
                            if k not in ('ext', 'pub')}
                           | {'ext_count': len(mod['ext']),
                              'pub_count': len(mod['pub'])}
                           for mod in metrics['modules']])
    with open(os.path.join(args.outdir, 'split-report.json'),
              'w', encoding='utf-8') as fh:
        json.dump(report, fh, indent=1, ensure_ascii=False)
    return 0

if __name__ == '__main__':
    sys.exit(main())
