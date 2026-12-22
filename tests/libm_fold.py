#!/usr/bin/env python3
"""Every libm function Vereda models (models/math.c) or turns into an intrinsic (libmToIntrinsics
in src/ir/load.cpp) folds on constant arguments (#590). Each is called on constants the walk sees
but LLVM does not (stored to globals in another function, so clang cannot fold the call with the
host's libm), and its result compared with a sentinel every type holds exactly; the call folds when
the walk makes no symbol and the formula keeps no floating-point operation, or its check folds to
false (for long double only the latter: x86_fp80's bit-vector encoding leaves no floating-point
operation to count, #614). Widening a native NaN to long double takes its bits, and natively
camada asserts what they are, an operation the call did not leave. Only the cases in OPEN may stay
unfolded, and one of them that folds fails too, so the list stays exact."""
import collections
import concurrent.futures
import os
import re
import subprocess
import sys
import tempfile

frontend, binary, clang = sys.argv[1:]
root = os.path.dirname(os.path.abspath(frontend))

OPEN = {
    # By design: past 2^20·π/2 sin and cos give a nondet value in [-1, 1].
    ('sin', 'big'), ('cos', 'big'),
    # By design: pow's underflow branch gives a nondet value in a range (between, betweenl).
    ('pow', 'tiny'), ('powf', 'tiny'), ('powl', 'tiny'),
}

functions = {}  # name -> (return type, parameter declarations)
# Expand the precision families before collecting their public signatures.
source = subprocess.check_output(
    [clang, '-E', '-P', '-include', os.path.join(root, 'models', 'prelude.h'),
     os.path.join(root, 'models', 'math.c')], text=True)
for ret, name, params in re.findall(
        r'^((?:long double|double|float|int|long long|long)\s*)(\w+)\s*\(([^)]*)\)\s*\{',
        source, re.M):
    functions[name] = (ret.strip(), [p.strip() for p in params.split(',')]
                       if params.strip() != 'void' else [])
with open(os.path.join(root, 'src', 'ir', 'load.cpp')) as f:
    lowered = re.findall(r'\{"(\w+)", Intrinsic::\w+\}', f.read()) + ['fmod']
assert lowered, 'libmToIntrinsics table not found'
ARITY = {'fma': 3, 'fmin': 2, 'fmax': 2, 'copysign': 2, 'fmod': 2}
for base in lowered:
    for suffix, ty in (('', 'double'), ('f', 'float'), ('l', 'long double')):
        functions.setdefault(base + suffix, (ty, [f'{ty} a{i}' for i in range(ARITY.get(base, 1))]))

CASES = ['normal', 'negative', 'zero', 'negzero', 'inf', 'nan', 'big', 'tiny']
EXTREMES = {'float': ('1e30f', '1e-45f'), 'double': ('1e300', '5e-324'),
            'long double': ('1e4000L', '4e-4951L')}
LATER = {'normal': ['2.0', '0.75'], 'negative': ['0.5', '-1.5'], 'inf': ['1.0', '2.0'],
         'nan': ['1.0', '2.0'], 'big': ['3.0', '1.0'], 'tiny': ['0.5', '1.0']}


def value(ty, case, k):
    """The k-th floating-point argument of type ty: the case's value first (and for every
    argument of a zero case), ordinary values after it."""
    if k and case not in ('zero', 'negzero'):
        return LATER[case][k - 1]
    big, tiny = EXTREMES[ty]
    return {'normal': '0.5', 'negative': '-3.25', 'zero': '0.0', 'negzero': '-0.0',
            'inf': '__builtin_inf()', 'nan': '__builtin_nan("")', 'big': big, 'tiny': tiny}[case]


def program(name, ret, params, case):
    globs, init, args, k = [], [], [], 0
    for i, p in enumerate(params):
        t = re.sub(r'\s+', ' ', re.sub(r'\w+$', '', p)).strip()  # the declaration without its name
        if t in EXTREMES:
            globs.append(f'{t} a{i};')
            init.append(f'a{i} = ({t})({value(t, case, k)});')
            args.append(f'a{i}')
            k += 1
        elif t in ('int', 'long', 'long long'):
            globs.append(f'{t} a{i};')
            init.append(f'a{i} = 3;')
            args.append(f'a{i}')
        elif t.endswith('*') and 'char' in t:
            args.append('""')
        elif t.endswith('*'):
            globs.append(f'{t[:-1].strip()} o{i};')
            args.append(f'&o{i}')
        else:
            raise ValueError(f'{name}: parameter {p}')
    if case != 'normal' and not k:
        return None  # no floating-point argument: one case is enough
    sentinel = '12345' if ret in ('int', 'long', 'long long') else '12345.5'
    return '\n'.join([
        'extern void __VERIFIER_assert(int);', f'{ret} {name}({", ".join(params) or "void"});',
        *globs, 'void init(void) {', *init, '}', 'int main(void) {', '  init();',
        f'  {ret} r = {name}({", ".join(args)});', f'  __VERIFIER_assert(r != {sentinel});',
        '  return 0;', '}', ''])


def run(job):
    name, case, path = job
    try:
        p = subprocess.run([sys.executable, frontend, '--clang', clang, '--bin', binary, '-m64',
                            path, '--no-incremental-bmc', '--dump-smt-only'],
                           capture_output=True, text=True, timeout=120, check=False)
    except subprocess.TimeoutExpired:
        return name, case, 'timed out'
    out = p.stdout + p.stderr
    walk = re.search(r'Walk time: [\d.]+s \(\d+ checks?, (\d+) symbols?', out)
    if not walk:
        return name, case, 'no walk: ' + (out.strip().splitlines() or [''])[-1][:100]
    ops = collections.Counter(re.findall(r'\((fp\.[A-Za-z]+|_ to_fp(?:_unsigned)?|_ fp\.to_[su]bv)',
                                         p.stdout))
    folded = re.search(r'^\(assert false\)\n\(check-sat\)', p.stdout, re.M)
    if walk.group(1) == '0' and (folded or (not ops and functions[name][0] != 'long double')):
        return name, case, None
    return name, case, f'{walk.group(1)} symbols ' + ' '.join(f'{o}:{n}' for o, n in ops.items())


with tempfile.TemporaryDirectory() as directory:
    jobs = []
    for name, (ret, params) in sorted(functions.items()):
        for case in CASES:
            source = program(name, ret, params, case)
            if source:
                path = os.path.join(directory, f'{name}_{case}.c')
                with open(path, 'w') as f:
                    f.write(source)
                jobs.append((name, case, path))
    with concurrent.futures.ThreadPoolExecutor(len(os.sched_getaffinity(0))) as pool:
        results = list(pool.map(run, jobs))

failures = [f'{n} {c}: does not fold ({why})' for n, c, why in results
            if why and (n, c) not in OPEN]
failures += [f'{n} {c}: folds now; remove it from OPEN' for n, c, why in results
             if not why and (n, c) in OPEN]
failures += [f'{n} {c}: in OPEN but not run' for n, c in OPEN - {(n, c) for n, c, _ in results}]
print(f'{len(results)} calls of {len(functions)} functions, {len(failures)} failures')
print('\n'.join(failures))
sys.exit(1 if failures else 0)
