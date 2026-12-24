#!/usr/bin/env python3
"""gen.py <out.c> <addr-or-lo-hi>...  : turn Ghidra's decompile of the original game code into C that runs on the VM mirror.
Rewrites: *(T *)(EXPR) -> V<T>(EXPR); pointer locals (T *p) become 32-bit VM addresses; PTR_DAT_xxx -> SL(0x...) (slot value);
DAT_xxx -> the variable at that address; typed pointer indexing p[i] -> V<T>(p + i*size).  Only straight data code is handled: anything else
fails to compile and gets fixed by hand in the *.fix list."""
import re, sys, os

SRC = 're/ghidra/game_en.c'
TYPES = {  # ghidra type -> (accessor, size)
    'int': ('Vi', 4), 'uint': ('Vu', 4), 'undefined4': ('Vu', 4), 'long': ('Vi', 4), 'ulong': ('Vu', 4), 'float': ('Vf', 4),
    'undefined1': ('Vb', 1), 'byte': ('Vb', 1), 'uchar': ('Vb', 1), 'bool': ('Vb', 1), 'char': ('Vc', 1), 'undefined': ('Vb', 1),
    'undefined2': ('Vus', 2), 'ushort': ('Vus', 2), 'short': ('Vs', 2), 'code': ('Vu', 4),
}

def load_funcs():
    txt = open(SRC).read()
    parts = re.split(r'\n// ===== ', txt)
    out = {}
    for p in parts[1:]:
        m = re.match(r'FUN_([0-9a-f]+) @', p)
        if m: out[int(m.group(1), 16)] = p
    return out

def match_paren(s, i):  # s[i] == '(' -> index of matching ')'
    d = 0
    for j in range(i, len(s)):
        if s[j] == '(': d += 1
        elif s[j] == ')':
            d -= 1
            if d == 0: return j
    raise ValueError('unbalanced')

def convert(body, ptrvars):
    s = body
    # *(T *)(EXPR)  and  *(T *)IDENT  -> Vt(EXPR)
    pat = re.compile(r'\*\((undefined\d?|u?int|u?char|byte|bool|short|ushort|float|long|ulong|code) ?\*\)\s*')
    while True:
        m = pat.search(s)
        if not m: break
        t = m.group(1); acc = TYPES[t][0]
        j = m.end()
        if s[j] == '(':
            k = match_paren(s, j)
            s = s[:m.start()] + acc + '(' + s[j + 1:k] + ')' + s[k + 1:]
        else:
            mm = re.match(r'[A-Za-z_][A-Za-z_0-9]*', s[j:])
            if not mm: raise ValueError('bad deref near ' + s[m.start():m.start() + 40])
            s = s[:m.start()] + acc + '(' + mm.group(0) + ')' + s[j + len(mm.group(0)):]
    # pointer locals: name[expr] -> V(name + (expr)*size) ; *name -> V(name)
    for name, (t, acc, size) in ptrvars.items():
        if size > 1:
            s = re.sub(r'(?<!\*)\b%s ([+-]) (-?\w+)\b(?!\s*\*)' % re.escape(name), lambda m: '%s %s (%s) * %d' % (name, m.group(1), m.group(2), size), s)
        while True:
            m = re.search(r'\b' + re.escape(name) + r'\[', s)
            if not m: break
            j = m.end() - 1
            k = s.index(']', j)
            idx = s[j + 1:k]
            s = s[:m.start()] + '%s(%s + (%s) * %d)' % (acc, name, idx, size) + s[k + 1:]
        s = re.sub(r'\*' + re.escape(name) + r'\b(?!\s*\()', '%s(%s)' % (acc, name), s)
    return s

def fix_ptr_arith(s, ptrvars):
    # p = p + K  /  p = p + -K  (typed pointer arithmetic scaled by element size)
    for name, (t, acc, size) in ptrvars.items():
        s = re.sub(r'\b%s = %s \+ (-?\w+|\([^;]*?\));' % (name, name), lambda m: '%s = %s + (%s) * %d;' % (name, name, m.group(1), size), s)
        s = re.sub(r'\b%s = %s - (-?\w+);' % (name, name), lambda m: '%s = %s - (%s) * %d;' % (name, name, m.group(1), size), s)
    return s

def gen_func(addr, src):
    head, _, rest = src.partition('\n')
    body = rest
    # drop leading comment lines/WARNING
    body = re.sub(r'/\*.*?\*/', '', body, flags=re.S)
    # signature
    msig = re.search(r'^([\w \*]+?)\s+(FUN_[0-9a-f]+)\(([^)]*)\)\s*\n*\{', body, re.M)
    if not msig: raise ValueError('no signature for %x' % addr)
    ret, name, params = msig.groups()
    ret = ret.strip()
    ptrvars = {}
    # typed pointer parameters and locals
    def conv_decl(line):
        m = re.match(r'\s*([\w ]+?) ?\*\s*(\w+)(;|,|$)', line)
        return m
    plist = [p.strip() for p in params.split(',') if p.strip() and p.strip() != 'void']
    newparams = []
    for p in plist:
        m = re.match(r'([\w ]+?)\s*\*\s*(\w+)$', p)
        if m and m.group(1).strip() in TYPES:
            t = m.group(1).strip(); ptrvars[m.group(2)] = (t, TYPES[t][0], TYPES[t][1]); newparams.append('uint32_t ' + m.group(2))
        else:
            m2 = re.match(r'(?:undefined\d?|u?int|char|byte|u?short|bool|long|float|code \*?)\s*\*?\s*(\w+)$', p)
            newparams.append(('int32_t ' if 'float' not in p else 'float ') + (m2.group(1) if m2 else p.split()[-1]))
    # body only
    bstart = body.index('{', msig.start())
    inner = body[bstart:]
    # Ghidra loses stack-slot temporaries: Copy(..., (int*)(esp-N)); x = StrToInt(unaff_reg)  -> a real scratch variable
    inner = re.sub(r'(FUN_00403eb4\((?:[^;]*?),\s*)\(int \*\)\(\(int\)register0x00000010 \+ -0x([0-9a-f]+)\)\);(\s*\w+ = FUN_00407fa4\()\w+\)',
                   lambda m: '%s&local_1%s);%slocal_1%s)' % (m.group(1), m.group(2), m.group(3), m.group(2)), inner)
    def _lcall(m):
        a = [x.strip() for x in m.group(3).split(',')] if m.group(3).strip() else ['']
        rest = (a[1:] + ['0', '0'])[:2]
        return 'LCALL(%s,%s,%s,%s);' % (m.group(1), m.group(2), rest[0], rest[1])
    inner = re.sub(r'\(\*\*\(code \*\*\)\(\*(\w+) \+ (0x[0-9a-f]+)\)\)\(([^;]*?)\);', _lcall, inner)
    inner = re.sub(r'\*\((undefined\d?|u?int|char|byte) \*\*\)', '*(undefined4 *)', inner)
    inner = re.sub(r'\(byte\)FUN_00455080', '1', inner)
    inner = re.sub(r'&(_?DAT_[0-9a-f]{8})', lambda m: 'ADDR_' + m.group(1).lstrip('_'), inner)
    inner = re.sub(r'\bHANDLE\b', 'uint32_t', inner)
    inner = re.sub(r'\(\*\*\(code \*\*\)\*\*\(undefined4 \*\*\)PTR_DAT_0046d1f0\)\s*\([^;]*?,\s*([^,;]+)\);', r'PICFILE(\1);', inner)
    inner = re.sub(r'\(\*\*\(code \*\*\)\(\*\*\(int \*\*\)PTR_DAT_0046d1f0 \+ 4\)\)\s*\([^;]*?,\s*"bmp.qda",\s*([^,;]+)\);', r'PICQDA(\1);', inner)
    inner = re.sub(r'(?<![\w"])"((?:[^"\\]|\\.)*)"', lambda m: 'VS("%s")' % m.group(1), inner)
    # declarations: pointer locals -> uint32_t
    def decl_sub(m):
        t = m.group(1).strip(); n = m.group(2)
        if t in TYPES:
            ptrvars[n] = (t, TYPES[t][0], TYPES[t][1])
            return '  uint32_t %s;' % n
        return m.group(0)
    inner = re.sub(r'^  ([\w ]+?) ?\* ?(\w+);$', decl_sub, inner, flags=re.M)
    inner = re.sub(r'^  ([\w ]+?) ?\*(\w+);$', decl_sub, inner, flags=re.M)
    # other local declarations -> int32_t/uint32_t
    def decl2(m):
        t, n = m.group(1), m.group(2)
        if t in ('uint', 'undefined4', 'ulong', 'undefined2', 'ushort', 'undefined1', 'byte', 'uchar', 'bool', 'undefined', 'code'):
            return '  uint32_t %s;' % n
        if t in ('int', 'long', 'char', 'short'):
            return '  int32_t %s;' % n
        if t == 'float': return '  float %s;' % n
        if t == 'longlong': return '  int64_t %s;' % n
        return m.group(0)
    inner = re.sub(r'^  (\w+) (\w+);$', decl2, inner, flags=re.M)
    inner = '\n'.join(l for l in inner.split('\n') if 'in_FS_OFFSET' not in l and not re.match(r'\s*undefined\d? auStack_\w+ ?\[', l)
                      and not re.match(r'\s*(undefined\d?|code|int) \*?(local_\w+|pcStack_\w+|uStack_\w+|puStack_\w+);', l) or re.match(r'\s*int local_', l))
    # fixed-size array locals (rect buffers): live in the VM scratch area like address-taken locals
    for m in re.finditer(r'^  (?:int|uint|undefined\d?|byte|char) (local_([0-9a-f]+)) \[(\d+)\];\n', inner, flags=re.M):
        inner = re.sub(r'\b%s\b' % m.group(1), 'LC(0x%s)' % m.group(2), inner)
    inner = re.sub(r'^  (?:int|uint|undefined\d?|byte|char) LC\(0x[0-9a-f]+\) \[\d+\];\n', '', inner, flags=re.M)
    inner = '\n'.join(l for l in inner.split('\n') if 'auStack_' not in l and 'in_stack_' not in l)
    inner = convert(inner, ptrvars)
    # slots and data
    inner = re.sub(r'\b(?:PTR_DAT|PTR_PTR|PTR_LAB|PTR_FUN)_([0-9a-f]{8})\b', lambda m: 'SL(0x%s)' % m.group(1)[1:], inner)
    inner = re.sub(r'\bADDR_DAT_([0-9a-f]{8})\b', lambda m: '0x%s' % m.group(1)[1:], inner)
    inner = re.sub(r'\b_?DAT_([0-9a-f]{8})\b', lambda m: ('Vf' if int(m.group(1), 16) < 0x468000 else 'Vi') + '(0x%s)' % m.group(1)[1:], inner)   # constants in the code section are floats (7.5f ...)
    # byte arrays through slots: SL(x)[e] -> Vb(SL(x)+(e)) ; *SL(x) -> Vb(SL(x))
    while True:
        m = re.search(r'SL\((0x[0-9a-f]+)\)\[', inner)
        if not m: break
        j = m.end() - 1; k = inner.index(']', j)
        inner = inner[:m.start()] + 'Vb(SL(%s) + (%s))' % (m.group(1), inner[j + 1:k]) + inner[k + 1:]
    inner = re.sub(r'\*SL\((0x[0-9a-f]+)\)', r'Vb(SL(\1))', inner)
    # locals whose address is taken live in a VM scratch area
    taken = {}
    for m in re.finditer(r'&local_([0-9a-f]+)', inner):
        x = int(m.group(1), 16)
        rect = re.search(r'FUN_00451354\([^;]*&local_%s' % m.group(1), inner) is not None
        for d in ((0, 4, 8, 12) if rect else (0,)): taken[x - d] = 1
    for x in taken:
        inner = re.sub(r'&local_%x\b' % x, 'LC(0x%x)' % x, inner)
        inner = re.sub(r'\blocal_%x\b' % x, 'Vi(LC(0x%x))' % x, inner)
    inner = re.sub(r'^\s*(?:undefined\d?|int|uint|code) (?:\*)?Vi\(LC\(0x[0-9a-f]+\)\);\n', '', inner, flags=re.M)
    inner = re.sub(r'^\s*\w+ \*?Vi\(LC\(0x[0-9a-f]+\)\);\n', '', inner, flags=re.M)
    # Ghidra byte/short members of a local: x._1_1_ etc.
    inner = re.sub(r'(\w+)\._(\d)_(\d)_ = ([^;]*);', lambda m: 'SB(%s,%s,%s,%s);' % (m.group(1), m.group(2), m.group(3), m.group(4)), inner)
    inner = re.sub(r'(\w+)\._(\d)_(\d)_', lambda m: 'GB(%s,%s,%s)' % (m.group(1), m.group(2), m.group(3)), inner)
    inner = re.sub(r'\(uint3\)(\w+)', r'(0xffffffu & \1)', inner)
    inner = '\n'.join(l for l in inner.split('\n') if 'register0x' not in l and not re.match(r'\s*(pc|pu|u|pb|pi)Stack_\w+ = ', l)
                      and 'thunk_FUN_00403' not in l)
    # casts to pointer-ish types in expressions
    inner = re.sub(r'\(\s*(?:undefined\d?|int|uint|byte|char) ?\*\)', '', inner)
    inner = inner.replace('(longlong)', '(int64_t)').replace('(ulonglong)', '(uint64_t)')
    inner = re.sub(r'\(undefined\d?\)', '(uint32_t)', inner)
    inner = re.sub(r'\(uint\)', '(uint32_t)', inner)
    inner = re.sub(r'\(byte\)', '(uint8_t)', inner)
    inner = re.sub(r"'\\x([0-9a-f]{2})'", lambda m: '0x' + m.group(1), inner)
    inner = inner.replace("'\\0'", '0')
    # the device has no real FPU: the one float compare in the game logic (camera scroll limit, tile height * (map height - 7.5) < y) is done in integers
    inner = re.sub(r'\(float\)(Vi\([^;{}]*?\))\s*\*\s*\(\(float\)(Vi\([^;{}]*?\))\s*-\s*Vf\(0x0459d98\)\)\s*<\s*\(float\)\((\w+ >> 5)\)',
                   r'\1 * (2 * \2 - 15) < 2 * (\3)', inner)
    extra = sorted(set(re.findall(r'\b((?:unaff|extraout)_\w+)\b', inner)))
    if extra:
        for n_ in extra: inner = re.sub(r'^  \w+ %s;\n' % n_, '', inner, flags=re.M)
        inner = inner.replace('{', '{\n  int32_t ' + ', '.join(extra) + ' = 0;', 1)
    r = 'int32_t'
    inner = re.sub(r'\breturn;', 'return 0;', inner)
    inner = re.sub(r'\n\}\s*$', '\n  return 0;\n}', inner.rstrip() + '\n')
    sig = '%s %s(%s)' % (r, name, ', '.join(newparams) if newparams else 'void')
    if 'LC(' in inner:      # address-taken locals live in a per-call frame of the VM stack
        isig = 'static %s %s_i(%s)' % (r, name, ', '.join(['uint32_t LCB'] + newparams))
        names = ', '.join(['b'] + [x.split()[-1] for x in newparams])
        wrap = '%s\n{\n  uint32_t b = vm_sp; vm_sp += 0x100;\n  %s r_ = %s_i(%s);\n  vm_sp = b;\n  return r_;\n}\n' % (sig, r, name, names)
        return sig, '%s\n%s\n%s' % (isig, inner, wrap)
    return sig, '%s\n%s\n' % (sig, inner)

def main():
    out = sys.argv[1]
    funcs = load_funcs()
    want = []; skip = set()
    for a in sys.argv[2:]:
        if a.startswith('-x'):
            skip.add(int(a[2:], 16)); continue
        if '-' in a:
            lo, hi = [int(x, 16) for x in a.split('-')]
            want += [x for x in sorted(funcs) if lo <= x <= hi]
        else:
            want.append(int(a, 16))
    protos = []; bodies = []; bad = []
    for a in want:
        if a in skip: continue
        try:
            sig, code = gen_func(a, funcs[a]); protos.append(sig + ';'); bodies.append(code)
        except Exception as e:
            bad.append((a, str(e)))
    with open(out[:-2] + '.h', 'w') as f:
        f.write('#include "vmcode.h"\n' + '\n'.join(protos) + '\n')
    with open(out, 'w') as f:
        f.write('/* generated by tools/gen.py from the Ghidra decompile of the original code (see Notes) - do not edit; fixes live in gen_fix.c */\n#include "%s"\n\n' % (os.path.basename(out)[:-2] + '.h'))
        f.write('\n'.join(bodies))
    for a, e in bad: print('SKIPPED %08x: %s' % (a, e), file=sys.stderr)
    print('%d functions, %d skipped' % (len(bodies), len(bad)))
main()
