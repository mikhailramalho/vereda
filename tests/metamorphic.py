#!/usr/bin/env python3
"""Metamorphic test runner for Vereda's regression suite.

Compiles each CORE C test (.c and .i) with the same clang flags vereda uses,
runs the verifier binary on the untransformed IR and on semantics-preserving
variants, and reports any test whose verdict or expectations differ from the
untransformed run.

Transforms:
  dead-used  Add an uncalled internal helper doing harmless local work and
             calling strlen on a string literal, retained via @llvm.compiler.used.
             Skips tests that use threads.
  reorder    Reverse the order of globals and of functions in the IR module.
  split      For single-file C tests, move every defined function except the
             entry function into a second translation unit (declarations in a
             generated header), compile both, and llvm-link them.
  rename     Rename every defined function and defined global to a fresh name,
             except main, the entry function, reach_error, __VERIFIER_*, and
             compiler/runtime/inline-asm symbols.
"""
import argparse
import concurrent.futures
import glob
import json
import os
import re
import resource
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO_ROOT = os.path.dirname(HERE)
if HERE not in sys.path:
    sys.path.insert(0, HERE)
if REPO_ROOT not in sys.path:
    sys.path.insert(0, REPO_ROOT)

import run as regress  # noqa: E402
from vereda_properties import enabled, profile_flags  # noqa: E402
from importlib.machinery import SourceFileLoader
vereda = SourceFileLoader("vereda", os.path.join(REPO_ROOT, "vereda")).load_module()
wrapper = SourceFileLoader("vereda_wrapper", os.path.join(REPO_ROOT, "vereda-wrapper.py")).load_module()

TRANSFORMS = ("dead-used", "reorder", "split", "rename")
DEFAULT_TIMEOUT = 300.0
DEFAULT_MEMORY_LIMIT = 4096

SVCOMP_VERDICT = re.compile(
    r"^(TRUE|FALSE_REACH|FALSE_DEREF|FALSE_FREE|FALSE_MEMTRACK|FALSE_MEMCLEANUP|"
    r"FALSE_OVERFLOW|FALSE_TERMINATION|FALSE_DATA_RACE|UNKNOWN)$",
    re.MULTILINE,
)

# Standard C / POSIX / runtime symbols that Vereda recognizes by name when
# defined or referenced; never rename these in the `rename` transform.
PRESERVED_NAMES = {
    "main", "reach_error", "abort", "exit", "_exit", "_Exit", "quick_exit",
    "__assert_fail", "__assert_perror_fail", "__assert", "atexit", "on_exit",
    "malloc", "calloc", "realloc", "free", "aligned_alloc", "posix_memalign",
    "valloc", "memalign", "alloca", "memcpy", "memmove", "memset", "memcmp",
    "strlen", "strnlen", "strcpy", "strncpy", "strcat", "strncat", "strcmp",
    "strncmp", "strchr", "strrchr", "strstr", "strdup", "strndup", "strtod",
    "strtof", "strtold", "strtol", "strtoul", "strtoll", "strtoull", "atoi",
    "atol", "atoll", "printf", "fprintf", "sprintf", "snprintf", "vprintf",
    "vfprintf", "vsprintf", "vsnprintf", "puts", "fputs", "putchar", "fputc",
    "getc", "fgetc", "getchar", "scanf", "fscanf", "sscanf", "fopen", "fclose",
    "fread", "fwrite", "fseek", "ftell", "rewind", "fflush", "feof", "ferror",
    "clearerr", "fileno", "perror", "setjmp", "_setjmp", "sigsetjmp",
    "longjmp", "_longjmp", "siglongjmp", "fesetround", "fegetround",
    "errno", "stdin", "stdout", "stderr", "optarg", "optind", "opterr",
    "optopt", "environ", "__errno_location",
}
PRESERVED_PREFIXES = (
    "__VERIFIER_", "__vereda_", "llvm.", "__ubsan_", "__asan_", "__msan_",
    "__tsan_", "__sanitizer_", "pthread_", "thrd_", "mtx_", "cnd_", "sem_",
)

THREAD_RE = re.compile(
    r"@(?:pthread_create|pthread_join|pthread_mutex_|pthread_cond_|pthread_rwlock_|"
    r"pthread_barrier_|pthread_spin_|thrd_create|thrd_join|sem_init|__VERIFIER_atomic_)\b"
)

# LLVM IR token regex for scanning outside comments and string literals.
IR_TOKEN_RE = re.compile(
    r';[^\n]*'                           # comment to end of line
    r'|c?"(?:[^"\n])*"'                  # string literal (LLVM uses \XX escapes, never \")
    r'|@"([^"\n]*)"'                     # quoted global/function identifier
    r'|@([0-9]+|[A-Za-z$._-][A-Za-z0-9$._-]*)'  # bare global/function/numbered identifier
)

DEFINE_NAME_RE = re.compile(
    r'^define\b[^@\n]*@(?:"([^"\n]+)"|([A-Za-z$._-][A-Za-z0-9$._-]*))\s*\('
)
GLOBAL_NAME_RE = re.compile(
    r'^@(?:"([^"\n]+)"|([A-Za-z$._-][A-Za-z0-9$._-]*))\s*=\s*(.*)$'
)
DECLARE_STRLEN_RE = re.compile(
    r'^(?:declare|define)\b([^@\n]*)@strlen\s*\(([^)\n]*)\)',
    re.MULTILINE,
)
COMPILER_USED_RE = re.compile(
    r'^(@llvm\.compiler\.used\s*=\s*appending\s+global\s*\[)(\d+)(\s*x\s*ptr\]\s*\[)([^\]]*)(\].*)$',
    re.MULTILINE,
)
INLINE_ASM_RE = re.compile(r'\basm\b[^"\n]*"([^"\n]*)"')
MODULE_ASM_RE = re.compile(r'^module\s+asm\s+"([^"\n]*)"', re.MULTILINE)


def svcomp_verdict_of(out):
    matches = SVCOMP_VERDICT.findall(out)
    return matches[-1] if matches else None


def check_expectations(desc, out):
    unmet = [f"EXPECT: {r}" for r in desc["EXPECT"] if not re.search(r, out, re.MULTILINE)]
    unmet += [f"EXPECT-NOT: {r}" for r in desc["EXPECT-NOT"] if re.search(r, out, re.MULTILINE)]
    return unmet


def test_id(test_path):
    stem = os.path.dirname(test_path) if os.path.basename(test_path) == "main.c" else test_path
    basename = os.path.basename(stem)
    if os.path.basename(test_path) != "main.c":
        basename = os.path.splitext(basename)[0]
    return os.path.basename(os.path.dirname(stem)) + "/" + basename


def discover_tests(suites, paths):
    """Return sorted list of CORE .c/.i test paths."""
    found = []
    if paths:
        for p in paths:
            ap = os.path.abspath(p)
            if os.path.isdir(ap):
                found.extend(sorted(
                    glob.glob(os.path.join(ap, "*.c"))
                    + glob.glob(os.path.join(ap, "*.i"))
                    + glob.glob(os.path.join(ap, "*", "main.c"))
                ))
            elif os.path.isfile(ap) and ap.endswith((".c", ".i")):
                found.append(ap)
    else:
        for suite in suites:
            sdir = os.path.join(HERE, suite)
            if not os.path.isdir(sdir):
                raise FileNotFoundError(f"test suite directory not found: {sdir}")
            found.extend(sorted(
                glob.glob(os.path.join(sdir, "*.c"))
                + glob.glob(os.path.join(sdir, "*.i"))
                + glob.glob(os.path.join(sdir, "*", "main.c"))
            ))
    # Deduplicate preserving order
    seen = set()
    unique = []
    for p in found:
        if p not in seen:
            seen.add(p)
            unique.append(p)
    return unique


def parse_frontend_run(run_tokens, sources, clang, binary, tmp):
    """Mirror vereda's argument parsing for one RUN line.

    Returns a dict with:
      args: parsed front-end namespace (I, D, m32, m64, std, property_file, invariant_witness, clang, bin)
      clang_flags: list of extra clang flags (target, sanitizers, ffp-contract, etc.)
      forwarded: list of flags forwarded to the vereda binary
      entry: entry function name (default "main")
      multi_property: bool
      witness_names: bool
      race_sites_enabled: bool
      dump_only: bool
      uses_threads_flag: bool
      preserved_run_names: set of function names explicitly named in flags
    """
    parser = argparse.ArgumentParser(add_help=False, allow_abbrev=False)
    parser.add_argument("--invariant-witness", metavar="FILE")
    parser.add_argument("-m32", action="store_true")
    parser.add_argument("-m64", action="store_true")
    parser.add_argument("--std", "-std")
    parser.add_argument("-I", action="append", default=[])
    parser.add_argument("-D", action="append", default=[])
    parser.add_argument("--keep-ir", action="store_true")
    parser.add_argument("--property-file")
    parser.add_argument("-v", "--verbose", action="store_true")

    expanded = []
    for arg in run_tokens:
        if arg.partition("=")[0] == "--ub-checks":
            value = "true" if vereda.boolean(arg) else "false"
            expanded += [f"{flag}={value}" for flag in vereda.UB_CHECKS]
        else:
            expanded.append(arg)
    checks, argv = {}, []
    for arg in expanded:
        name = arg.partition("=")[0]
        if name in vereda.SANITIZERS or name == "--overflow-check":
            for flag in vereda.OVERFLOW if name == "--overflow-check" else (name,):
                checks[flag] = vereda.boolean(arg)
        else:
            argv.append(arg)
    args, rest = parser.parse_known_args(argv)
    args.clang = clang
    args.bin = binary
    sanitize = {vereda.SANITIZERS[flag] for flag, on in checks.items() if on}
    flags = ["-m32"] * args.m32 + ["-m64"] * args.m64 + ["-ffp-contract=off"]
    if args.std is not None:
        flags.append("-std=" + args.std)
    entry_name = "main"
    if args.property_file:
        entry_name, prop, required = wrapper.read_property(args.property_file)
        sanitize.update(vereda.SANITIZERS[flag] for flag in required)
        rest += ["--entry", entry_name] + profile_flags(
            prop, args.property_file, enabled(rest, "--ub-pointer-check", True))
        names = {a.partition("=")[0] for a in rest}
        off = {"--no-incremental-bmc", "--unwind", "--unwindsetname"}
        incremental = "--incremental-bmc" in names or not off & names
        if incremental and not {"--max-k-step", "--unlimited-k-steps"} & names:
            rest += ["--unlimited-k-steps"] + ([] if "--k-step" in names else ["--k-step", "2"])
        if "--witness" not in names:
            rest += ["--witness", "witness.yml"]
    if sanitize:
        flags += [f + ",".join(sorted(sanitize)) for f in ("-fsanitize=", "-fsanitize-trap=")]
        flags.append("-fsanitize-debug-trap-reasons=none")
        rest.append("--sanitized=" + ",".join(sorted(sanitize)))

    forwarded = [a for a in rest if not a.endswith(vereda.SOURCE_EXTS + vereda.IR_EXTS)]
    if any(i.endswith((".c", ".i")) and vereda.mentions(i, "fesetround") for i in sources):
        flags.append("-frounding-math")

    selection = argparse.ArgumentParser(add_help=False, allow_abbrev=False)
    selection.add_argument("--entry", default=None)
    selection.add_argument("--function", default=None)
    selection.add_argument("--unwindsetname", action="append", default=[])
    selected, _ = selection.parse_known_args(forwarded)
    if selected.entry:
        entry_name = selected.entry
    elif selected.function:
        entry_name = selected.function

    preserved_run_names = {entry_name}
    for spec in selected.unwindsetname:
        for part in spec.split(","):
            fn = part.split(":")[0].strip()
            if fn:
                preserved_run_names.add(fn)

    div_by_zero = True
    count_zero = False
    float_cast_overflow = False
    alignment = False
    pointer_check = True
    vla_size = True
    multi_property = False
    termination_mode = False
    runtime_checks = True
    error_call = None
    data_race = False
    deadlock = False
    for flag in forwarded:
        name = flag.partition("=")[0]
        if name == "--ub-div-by-zero-check":
            div_by_zero = vereda.boolean(flag)
        if name == "--ub-count-zero-check":
            count_zero = vereda.boolean(flag)
        if name == "--ub-float-cast-overflow-check":
            float_cast_overflow = vereda.boolean(flag)
        if name == "--ub-pointer-check":
            pointer_check = vereda.boolean(flag)
        if name == "--vla-size-check":
            vla_size = vereda.boolean(flag)
        if name == "--ub-alignment-check":
            alignment = vereda.boolean(flag)
        if name == "--multi-property":
            multi_property = vereda.boolean(flag)
        if name == "--termination":
            termination_mode = vereda.boolean(flag)
        if name == "--runtime-checks":
            runtime_checks = vereda.boolean(flag)
        if name == "--error-call":
            error_call = flag.partition("=")[2] or None
        if name == "--ub-data-race-check":
            data_race = vereda.boolean(flag)
        if name == "--deadlock-check":
            deadlock = vereda.boolean(flag)
    if termination_mode:
        runtime_checks = False
        pointer_check = False

    if runtime_checks:
        if vla_size:
            flags += ["-fsanitize=vla-bound", "-fsanitize-trap=vla-bound",
                      "-fsanitize-debug-trap-reasons=none"]
        if count_zero:
            flags += ["-fsanitize=builtin", "-fno-sanitize-recover=builtin",
                      "-fsanitize-debug-trap-reasons=none"]
        if float_cast_overflow:
            flags += ["-fsanitize=float-cast-overflow", "-fno-sanitize-recover=float-cast-overflow",
                      "-fsanitize-debug-trap-reasons=none"]
        if alignment:
            flags += ["-fno-builtin-memcpy", "-fno-builtin-memmove"]
        if div_by_zero:
            flags += ["-fsanitize=integer-divide-by-zero",
                      "-fno-sanitize-recover=integer-divide-by-zero",
                      "-fsanitize-debug-trap-reasons=none"]

    if pointer_check:
        flags += ["-fsanitize=nonnull-attribute", "-fsanitize-recover=nonnull-attribute"]
        flags += ["-fsanitize=array-bounds", "-fsanitize-trap=array-bounds",
                  "-fsanitize-debug-trap-reasons=none"]

    if multi_property:
        assert_dir = os.path.join(tmp, "_vereda_assert")
        os.makedirs(assert_dir, exist_ok=True)
        with open(os.path.join(assert_dir, "assert.h"), "w", encoding="utf-8") as f:
            f.write(vereda.ASSERT_HEADER)
        flags += ["-isystem", assert_dir]

    flag_names = {a.partition("=")[0] for a in forwarded}
    witness_names = (
        error_call
        and "--witness" in flag_names
        and bool({"--k-induction", "--k-induction-parallel"} & flag_names)
    )
    race_sites_enabled = "--witness" in flag_names and data_race
    dump_only = bool({"--dump-smt-only", "--dump-ir-only"} & flag_names)
    uses_threads_flag = data_race or deadlock
    return {
        "args": args,
        "clang_flags": flags,
        "forwarded": forwarded,
        "entry": entry_name,
        "multi_property": multi_property,
        "witness_names": witness_names,
        "race_sites_enabled": race_sites_enabled,
        "dump_only": dump_only,
        "uses_threads_flag": uses_threads_flag,
        "preserved_run_names": preserved_run_names,
    }


def compile_sources_to_ll(cfg, sources, workdir, timeout):
    """Compile C/i sources to a single textual .ll file, mirroring vereda.

    Returns (ir_path, extra_env, extra_forwarded) or (None, None, None) on failure.
    """
    args = cfg["args"]
    flags = cfg["clang_flags"]
    contracts = "-fsanitize=nonnull-attribute" in flags
    irs = []
    declarations = []
    extra_env = {}
    race_sites = None
    if cfg["race_sites_enabled"]:
        race_sites = os.path.join(workdir, "race-sites")
        extra_env["VEREDA_RACE_SITES"] = race_sites

    for index, source in enumerate(sources):
        compiled, mapping = vereda.physical_lines(source, workdir)
        clang_cmd = vereda.clang_command(args, flags, mapping)
        ir = os.path.join(workdir, f"{index}-{os.path.basename(source)}.ll")
        clang_s = list(clang_cmd)
        clang_s[clang_s.index("-c")] = "-S"
        res = subprocess.run(
            clang_s + [compiled, "-o", ir],
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            check=False, timeout=timeout,
        )
        if res.returncode != 0:
            return None, None, None
        if contracts:
            vereda.declaration_contracts(clang_s, compiled, ir)
        if race_sites and source.endswith((".c", ".i")):
            try:
                vereda.write_race_sites(clang_s + [compiled], source, race_sites)
            except (ValueError, OSError, RecursionError):
                pass
        if cfg["witness_names"] and source.endswith((".c", ".i")):
            evidence = vereda.witness_declarations(clang_s + [compiled], ir + ".decls", source)
            if evidence:
                with open(evidence, encoding="ascii") as stream:
                    declarations.extend(json.load(stream))
        irs.append(ir)

    if declarations:
        decl_path = os.path.join(workdir, "linked.decls")
        with open(decl_path, "w", encoding="ascii") as stream:
            json.dump(declarations, stream, separators=(",", ":"))
        extra_env["VEREDA_WITNESS_DECLS"] = decl_path

    if len(irs) == 1:
        linked_ir = irs[0]
    else:
        linked_ir = os.path.join(workdir, "linked.ll")
        link_cmd = [vereda.llvm_tool(args.clang, "llvm-link"), "-S"] + irs + ["-o", linked_ir]
        res = subprocess.run(
            link_cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            check=False, timeout=timeout,
        )
        if res.returncode != 0:
            return None, None, None

    extra_forwarded = []
    if args.invariant_witness and len(sources) == 1:
        k_on = any(
            vereda.boolean(f) for f in cfg["forwarded"]
            if f.partition("=")[0] in ("--k-induction", "--k-induction-parallel")
        )
        if k_on:
            def _run_quiet(cmd):
                return subprocess.run(
                    cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                    check=False, timeout=timeout,
                ).returncode
            try:
                markers = list(vereda.compile_markers(args, flags, sources[0], workdir, _run_quiet))
                extra_forwarded.extend(markers)
            except ValueError:
                return None, None, None

    return linked_ir, extra_env, extra_forwarded


# ---------------------------------------------------------------------------
# Transforms
# ---------------------------------------------------------------------------

def _fresh_name(ir_text, base):
    name = base
    n = 0
    while f"@{name}" in ir_text:
        n += 1
        name = f"{base}_{n}"
    return name


def _pointer_width_bits(ir_text):
    m = re.search(r'^target\s+datalayout\s*=\s*"([^"]*)"', ir_text, re.MULTILINE)
    if m and re.search(r'(?:^|-)p(?:0)?:32:', m.group(1)):
        return 32
    m = re.search(r'^target\s+triple\s*=\s*"([^"]*)"', ir_text, re.MULTILINE)
    if m and re.match(r'(?:i[3-6]86|arm|mips|riscv32)', m.group(1)):
        return 32
    return 64


def transform_dead_used(ir_text, cfg):
    """Add an uncalled internal helper doing local arithmetic + strlen on a literal,
    retained by @llvm.compiler.used. Skip tests using threads."""
    if cfg["uses_threads_flag"] or THREAD_RE.search(ir_text):
        return None, "uses threads"

    str_name = _fresh_name(ir_text, "meta_dead_str")
    fn_name = _fresh_name(ir_text, "meta_dead_fn")

    # Determine strlen signature: reuse existing declaration/definition if present.
    need_strlen_decl = True
    strlen_ret = "i32" if _pointer_width_bits(ir_text) == 32 else "i64"
    strlen_call_ok = True
    m_strlen = DECLARE_STRLEN_RE.search(ir_text)
    if m_strlen:
        need_strlen_decl = False
        prefix, params = m_strlen.group(1), m_strlen.group(2).strip()
        # Extract return type right before @strlen.
        ret_m = re.search(r'\b(i\d+)\s*$', prefix.strip())
        param_parts = [p.strip() for p in params.split(",") if p.strip()]
        if ret_m and len(param_parts) == 1 and re.search(r'\bptr\b', param_parts[0]):
            strlen_ret = ret_m.group(1)
        else:
            strlen_call_ok = False

    if not strlen_call_ok:
        return None, "incompatible strlen declaration"

    lines = [
        f'@{str_name} = private unnamed_addr constant [5 x i8] c"meta\\00", align 1',
    ]
    if need_strlen_decl:
        lines.append(f"declare {strlen_ret} @strlen(ptr)")

    body = [
        f"define internal i32 @{fn_name}() {{",
        "entry:",
        "  %x = alloca i32, align 4",
        "  store i32 7, ptr %x, align 4",
        "  %v = load i32, ptr %x, align 4",
        "  %a = add nsw i32 %v, 11",
        f"  %len = call {strlen_ret} @strlen(ptr @{str_name})",
    ]
    ret_bits = int(strlen_ret[1:])
    if ret_bits > 32:
        body.append(f"  %t = trunc {strlen_ret} %len to i32")
    elif ret_bits < 32:
        body.append(f"  %t = zext {strlen_ret} %len to i32")
    else:
        body.append("  %t = add i32 %len, 0")
    body.extend([
        "  %r = add i32 %a, %t",
        "  ret i32 %r",
        "}",
    ])
    lines.extend(body)
    snippet = "\n".join(lines) + "\n"

    # Update existing @llvm.compiler.used or append a new one.
    m_used = COMPILER_USED_RE.search(ir_text)
    if m_used:
        count = int(m_used.group(2)) + 1
        existing = m_used.group(4).strip()
        new_elems = f"{existing}, ptr @{fn_name}" if existing else f"ptr @{fn_name}"
        replacement = f"{m_used.group(1)}{count}{m_used.group(3)}{new_elems}{m_used.group(5)}"
        out = ir_text[:m_used.start()] + replacement + ir_text[m_used.end():]
        out = out.rstrip("\n") + "\n\n" + snippet
    else:
        out = (
            ir_text.rstrip("\n")
            + "\n\n"
            + snippet
            + f'@llvm.compiler.used = appending global [1 x ptr] [ptr @{fn_name}], '
            + 'section "llvm.metadata"\n'
        )
    return out, None


def transform_reorder(ir_text):
    """Reverse the order of globals and of functions in the textual IR module."""
    lines = ir_text.splitlines(keepends=True)
    # Parse into top-level items: ("other", text), ("global", text), ("func", text).
    items = []
    i = 0
    n = len(lines)
    while i < n:
        line = lines[i]
        if line.startswith("define "):
            buf = [line]
            i += 1
            while i < n:
                buf.append(lines[i])
                if lines[i].rstrip("\r\n") == "}":
                    i += 1
                    break
                i += 1
            items.append(("func", "".join(buf)))
        elif line.startswith("declare "):
            items.append(("func", line))
            i += 1
        elif line.startswith("@") and "=" in line:
            items.append(("global", line))
            i += 1
        else:
            items.append(("other", line))
            i += 1

    global_idxs = [idx for idx, (kind, _) in enumerate(items) if kind == "global"]
    func_idxs = [idx for idx, (kind, _) in enumerate(items) if kind == "func"]
    if len(global_idxs) < 2 and len(func_idxs) < 2:
        return None, "fewer than two globals and fewer than two functions"

    out = [text for _, text in items]
    for dst, src in zip(global_idxs, reversed(global_idxs)):
        out[dst] = items[src][1]
    for dst, src in zip(func_idxs, reversed(func_idxs)):
        out[dst] = items[src][1]

    # Unnamed numeric globals (@0, @1, ...) must appear in ascending order in .ll.
    # Renumber them to match their new positions and update all references.
    num_map = {}
    next_num = 0
    for idx in global_idxs:
        m = re.match(r"^@(\d+)\s*=", out[idx])
        if m:
            old_num = m.group(1)
            new_num = str(next_num)
            next_num += 1
            if old_num != new_num:
                num_map[old_num] = new_num
    result = "".join(out)
    if num_map:
        def _renum(match):
            bare = match.group(2)
            if bare is not None and bare in num_map:
                return "@" + num_map[bare]
            return match.group(0)
        result = IR_TOKEN_RE.sub(_renum, result)
    return result, None


def _is_preserved_symbol(name, extra_preserved):
    if name in PRESERVED_NAMES or name in extra_preserved:
        return True
    return name.startswith(PRESERVED_PREFIXES)


def _format_ir_ident(name):
    if re.fullmatch(r"[A-Za-z$._-][A-Za-z0-9$._-]*", name):
        return name
    return f'"{name}"'


def transform_rename(ir_text, cfg):
    """Rename every defined function and defined global to a fresh name, except
    main, entry, reach_error, __VERIFIER_*, and runtime/asm symbols."""
    if cfg.get("args") and cfg["args"].invariant_witness:
        return None, "uses --invariant-witness"
    # Inline or module asm may refer to functions or globals by linker name
    # (including pasted operands or __asm__ aliases), so skip renaming those modules.
    if INLINE_ASM_RE.search(ir_text) or MODULE_ASM_RE.search(ir_text):
        return None, "contains inline asm"

    # Symbols used in comdat($name) are preserved to keep comdat groups valid.
    comdat_names = set(re.findall(r'comdat\(\$(?:"([^"]+)"|([A-Za-z$._-][A-Za-z0-9$._-]*))\)', ir_text))
    preserved = set(cfg["preserved_run_names"])
    for a, b in comdat_names:
        preserved.add(a or b)

    def_funcs = []
    def_globals = []
    seen = set()
    for line in ir_text.splitlines():
        m_fn = DEFINE_NAME_RE.match(line)
        if m_fn:
            name = m_fn.group(1) or m_fn.group(2)
            if name not in seen and not _is_preserved_symbol(name, preserved):
                seen.add(name)
                def_funcs.append(name)
            continue
        m_gv = GLOBAL_NAME_RE.match(line)
        if m_gv:
            name = m_gv.group(1) or m_gv.group(2)
            rhs = m_gv.group(3)
            # Skip external declarations (no initializer in this module).
            if re.match(r'^(?:external|extern_weak)\b', rhs):
                continue
            if name not in seen and not _is_preserved_symbol(name, preserved):
                seen.add(name)
                def_globals.append(name)

    if not def_funcs and not def_globals:
        return None, "no renameable internal functions or globals"

    rename_map = {}
    counter = 0
    for name in def_funcs:
        fresh = f"meta_fn_{counter}"
        while f"@{fresh}" in ir_text:
            counter += 1
            fresh = f"meta_fn_{counter}"
        counter += 1
        rename_map[name] = fresh
    counter = 0
    for name in def_globals:
        fresh = f"meta_gv_{counter}"
        while f"@{fresh}" in ir_text:
            counter += 1
            fresh = f"meta_gv_{counter}"
        counter += 1
        rename_map[name] = fresh

    def replace_token(match):
        quoted = match.group(1)
        bare = match.group(2)
        if quoted is not None:
            new = rename_map.get(quoted)
            return "@" + _format_ir_ident(new) if new is not None else match.group(0)
        if bare is not None:
            new = rename_map.get(bare)
            return "@" + _format_ir_ident(new) if new is not None else match.group(0)
        return match.group(0)

    out = IR_TOKEN_RE.sub(replace_token, ir_text)
    return out, rename_map


# ---------------------------------------------------------------------------
# Split transform (C source -> header + tu1.c + tu2.c -> llvm-link)
# ---------------------------------------------------------------------------

def _strip_storage_specifiers(decl_bytes, keywords):
    """Remove specified standalone C keywords (e.g. static, inline) outside strings/comments."""
    pattern = re.compile(
        rb'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|'
        rb'\b(?:' + b"|".join(keywords) + rb')\b',
        re.S,
    )
    def repl(m):
        tok = m.group(0)
        if tok in keywords:
            return b" " * len(tok)
        return tok
    return pattern.sub(repl, decl_bytes)


def _find_decl_semicolon(text, start_offset):
    """Find the terminating ';' of a top-level declaration starting at start_offset."""
    depth = 0
    for word, pos, stop in vereda.source_tokens(text, start_offset):
        if word in (b"(", b"{", b"["):
            depth += 1
        elif word in (b")", b"}", b"]"):
            depth -= 1
        elif word == b";" and depth == 0:
            return pos, stop
    return None, None


def _make_extern_var_decl(decl_bytes, storage_class):
    """Convert a file-scope variable definition into an extern declaration without initializers."""
    cleaned = decl_bytes
    if storage_class == "static":
        cleaned = _strip_storage_specifiers(cleaned, (b"static",))
    # Strip initializers (= expr) at parenthesis/brace/bracket depth 0.
    out = bytearray()
    depth = 0
    skipping_init = False
    i = 0
    n = len(cleaned)
    while i < n:
        c = cleaned[i:i + 1]
        if c == b"/" and cleaned[i:i + 2] == b"/*":
            end = cleaned.find(b"*/", i + 2)
            end = n if end == -1 else end + 2
            if not skipping_init:
                out.extend(cleaned[i:end])
            i = end
            continue
        if c == b"/" and cleaned[i:i + 2] == b"//":
            end = cleaned.find(b"\n", i + 2)
            end = n if end == -1 else end + 1
            if not skipping_init:
                out.extend(cleaned[i:end])
            i = end
            continue
        if c in (b'"', b"'"):
            quote = c
            j = i + 1
            while j < n:
                if cleaned[j:j + 1] == b"\\":
                    j += 2
                elif cleaned[j:j + 1] == quote:
                    j += 1
                    break
                else:
                    j += 1
            if not skipping_init:
                out.extend(cleaned[i:j])
            i = j
            continue
        if c in (b"(", b"{", b"["):
            depth += 1
            if not skipping_init:
                out.extend(c)
        elif c in (b")", b"}", b"]"):
            depth -= 1
            if not skipping_init:
                out.extend(c)
        elif depth == 0 and c == b"=":
            skipping_init = True
        elif depth == 0 and c in (b",", b";"):
            skipping_init = False
            out.extend(c)
        else:
            if not skipping_init:
                out.extend(c)
        i += 1
    result = bytes(out).strip()
    if not re.match(rb"\bextern\b", result):
        result = b"extern " + result
    return result


def _loc_main_offset(point):
    if not isinstance(point, dict):
        return None
    if "expansionLoc" in point or "includedFrom" in point:
        return None
    return point.get("offset")


def _in_main_file(point):
    """True if point (or its expansionLoc) lies in the main source file."""
    if not isinstance(point, dict):
        return False
    loc = point.get("expansionLoc", point)
    return "offset" in loc and "includedFrom" not in loc


def transform_split(source, cfg, workdir, timeout):
    """Split a single-file C test into a shared header, tu1.c (globals + entry),
    and tu2.c (all other defined functions), compile both, and llvm-link them.

    Returns (linked_ir, extra_env, skip_reason).
    """
    args = cfg["args"]
    if args.invariant_witness:
        return None, None, "uses --invariant-witness"

    compiled, _ = vereda.physical_lines(source, workdir)
    with open(compiled, "rb") as f:
        text = f.read()

    # Skip if #undef appears, or #define appears after the first function body,
    # since moving declarations into a shared header could change macro values.
    flags = cfg["clang_flags"]
    clang_cmd = vereda.clang_command(args, flags, [])
    syntax = [a for a in clang_cmd if a not in ("-c", "-S", "-emit-llvm")]
    syntax += ["-iquote", os.path.dirname(os.path.abspath(source))]
    ast_cmd = syntax + ["-fsyntax-only", "-Xclang", "-ast-dump=json", compiled]
    try:
        proc = subprocess.run(
            ast_cmd, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
            check=False, timeout=timeout,
        )
    except subprocess.TimeoutExpired:
        return None, None, "ast dump timed out"
    if proc.returncode != 0:
        return None, None, "ast dump failed"

    import io
    try:
        decls = list(vereda.ast_declarations(io.BytesIO(proc.stdout)))
    except ValueError:
        return None, None, "ast parse failed"

    entry_name = cfg["entry"]
    entry_funcs = []
    other_funcs = []
    static_func_decls = []
    var_groups = {}   # begin_offset -> list of VarDecl nodes
    type_starts = set()

    for node in decls:
        kind = node.get("kind")
        if node.get("isImplicit"):
            continue
        rng = node.get("range", {})
        pt_begin = rng.get("begin", {})
        pt_end = rng.get("end", {})
        if not _in_main_file(pt_begin):
            continue
        begin = _loc_main_offset(pt_begin)
        if kind in ("RecordDecl", "EnumDecl"):
            if begin is not None:
                type_starts.add(begin)
            continue
        if kind == "FunctionDecl":
            body = next((c for c in node.get("inner", []) if c.get("kind") == "CompoundStmt"), None)
            if body is not None:
                if begin is None:
                    return None, None, "macro-expanded function definition"
                brng = body.get("range", {})
                b_begin = _loc_main_offset(brng.get("begin", {}))
                b_end = _loc_main_offset(brng.get("end", {}))
                if b_begin is None or b_end is None:
                    return None, None, "macro-expanded function body"
                info = {
                    "name": node.get("name", ""),
                    "decl_begin": begin,
                    "body_begin": b_begin,
                    "body_end": b_end + 1,  # inclusive of '}'
                    "static": node.get("storageClass") == "static",
                    "inline": bool(node.get("inline")),
                }
                if info["name"] == entry_name:
                    entry_funcs.append(info)
                else:
                    other_funcs.append(info)
            elif node.get("storageClass") == "static" or node.get("inline"):
                if begin is None:
                    return None, None, "macro-expanded static prototype"
                static_func_decls.append((begin, pt_end, node.get("name", "")))
        elif kind == "VarDecl":
            if node.get("storageClass") != "extern":
                if begin is None:
                    return None, None, "macro-expanded variable definition"
                var_groups.setdefault(begin, []).append(node)

    if not entry_funcs or not other_funcs:
        return None, None, "no non-entry functions to split"

    first_fn_pos = min(f["decl_begin"] for f in entry_funcs + other_funcs)
    # Check for #undef or mid-file #define after first function.
    if re.search(rb"^[ \t]*#[ \t]*undef\b", text, re.MULTILINE):
        return None, None, "contains #undef"
    if re.search(rb"^[ \t]*#[ \t]*define\b", text[first_fn_pos:], re.MULTILINE):
        return None, None, "contains #define after first function"

    # Bail out cleanly if any file-scope VarDecl shares its start with an inline struct/enum def.
    for v_begin in var_groups:
        if v_begin in type_starts:
            return None, None, "inline record/enum variable definition"

    # Resolve full spans for VarDecl groups.
    var_spans = []
    for v_begin, nodes in sorted(var_groups.items()):
        semi_pos, semi_stop = _find_decl_semicolon(text, v_begin)
        if semi_pos is None:
            return None, None, "could not locate variable declaration end"
        storage = "static" if any(n.get("storageClass") == "static" for n in nodes) else ""
        var_spans.append((v_begin, semi_stop, storage))

    # Build edits for split_common.h (non-overlapping spans).
    edits = []  # (start, end, replacement_bytes)
    moved_names = {f["name"] for f in other_funcs}

    for f in entry_funcs + other_funcs:
        header_part = text[f["decl_begin"]:f["body_begin"]]
        if f["static"] or f["inline"]:
            header_part = _strip_storage_specifiers(
                header_part, (b"static", b"inline", b"__inline__", b"__inline")
            )
        edits.append((f["decl_begin"], f["body_end"], header_part.rstrip() + b";"))

    for f_begin, f_end, f_name in static_func_decls:
        if f_name in moved_names or f_name == entry_name:
            semi_pos, semi_stop = _find_decl_semicolon(text, f_begin)
            if semi_pos is None:
                return None, None, "could not locate static prototype end"
            proto = _strip_storage_specifiers(
                text[f_begin:semi_stop], (b"static", b"inline", b"__inline__", b"__inline")
            )
            edits.append((f_begin, semi_stop, proto))

    for v_begin, v_stop, storage in var_spans:
        extern_decl = _make_extern_var_decl(text[v_begin:v_stop], storage)
        edits.append((v_begin, v_stop, extern_decl))

    edits.sort(key=lambda e: e[0])
    for idx in range(len(edits) - 1):
        if edits[idx][1] > edits[idx + 1][0]:
            return None, None, "overlapping declaration spans"

    header_buf = bytearray()
    cursor = 0
    for start, end, repl in edits:
        header_buf.extend(text[cursor:start])
        header_buf.extend(repl)
        cursor = end
    header_buf.extend(text[cursor:])

    split_dir = os.path.join(workdir, "split")
    os.makedirs(split_dir, exist_ok=True)
    header_path = os.path.join(split_dir, "split_common.h")
    with open(header_path, "wb") as f:
        f.write(header_buf)

    # tu1.c: #include "split_common.h" + variable definitions (static stripped) + entry function(s).
    tu1_parts = [b'#include "split_common.h"\n']
    tu1_items = []
    for v_begin, v_stop, storage in var_spans:
        v_text = text[v_begin:v_stop]
        if storage == "static":
            v_text = _strip_storage_specifiers(v_text, (b"static",))
        tu1_items.append((v_begin, v_text))
    for f in entry_funcs:
        f_text = text[f["decl_begin"]:f["body_end"]]
        if f["static"] or f["inline"]:
            prefix = _strip_storage_specifiers(
                text[f["decl_begin"]:f["body_begin"]],
                (b"static", b"inline", b"__inline__", b"__inline"),
            )
            f_text = prefix + text[f["body_begin"]:f["body_end"]]
        tu1_items.append((f["decl_begin"], f_text))
    tu1_items.sort(key=lambda x: x[0])
    for _, chunk in tu1_items:
        tu1_parts.append(chunk + b"\n")

    # tu2.c: #include "split_common.h" + all non-entry functions (static/inline stripped).
    tu2_parts = [b'#include "split_common.h"\n']
    for f in sorted(other_funcs, key=lambda x: x["decl_begin"]):
        prefix = text[f["decl_begin"]:f["body_begin"]]
        if f["static"] or f["inline"]:
            prefix = _strip_storage_specifiers(
                prefix, (b"static", b"inline", b"__inline__", b"__inline")
            )
        tu2_parts.append(prefix + text[f["body_begin"]:f["body_end"]] + b"\n")

    ext = ".c"  # Both TUs include split_common.h, so compile as C (not .i).
    tu1_path = os.path.join(split_dir, "tu1" + ext)
    tu2_path = os.path.join(split_dir, "tu2" + ext)
    with open(tu1_path, "wb") as f:
        f.write(b"\n".join(tu1_parts))
    with open(tu2_path, "wb") as f:
        f.write(b"\n".join(tu2_parts))

    # Compile both TUs with original include search path for relative #includes.
    split_cfg = dict(cfg)
    split_cfg["clang_flags"] = list(cfg["clang_flags"]) + [
        "-iquote", os.path.dirname(os.path.abspath(source)),
        "-iquote", split_dir,
    ]
    linked_ir, extra_env, _ = compile_sources_to_ll(split_cfg, [tu1_path, tu2_path], split_dir, timeout)
    if linked_ir is None:
        return None, None, "split failed to compile or link"
    return linked_ir, extra_env, None


# ---------------------------------------------------------------------------
# Running the verifier binary and comparing results
# ---------------------------------------------------------------------------

def run_binary(binary, forwarded, ir_path, desc, test_path, timeout, memory_limit, extra_env):
    """Run the verifier binary on ir_path under run.py's limits."""
    cwd = desc["CWD"].replace("%S", os.path.dirname(test_path)) or None
    cmd = [binary, "--no-banner"] + forwarded + [ir_path]

    with tempfile.TemporaryDirectory(prefix="vereda-meta-run-") as tmp:
        out_path = os.path.join(tmp, "vereda-meta-output")
        env = dict(os.environ)
        env["TMPDIR"] = tmp
        env.pop("VEREDA_WITNESS_DECLS", None)
        env.pop("VEREDA_RACE_SITES", None)
        if extra_env:
            env.update(extra_env)

        start = time.monotonic()
        with open(out_path, "w+", encoding="utf-8", errors="replace") as out, \
             subprocess.Popen(
                 cmd, cwd=cwd or tmp, stdout=out, stderr=subprocess.STDOUT,
                 start_new_session=True, preexec_fn=regress.limits(memory_limit),
                 env=env,
             ) as proc:
            try:
                proc.wait(timeout=timeout)
            except subprocess.TimeoutExpired:
                import signal
                os.killpg(proc.pid, signal.SIGKILL)
                proc.wait()
                return {
                    "status": "timeout",
                    "verdict": "TIMEOUT",
                    "svcomp": None,
                    "unmet": [],
                    "expect_ok": False,
                    "wall": time.monotonic() - start,
                    "returncode": None,
                }
            except BaseException:
                import signal
                os.killpg(proc.pid, signal.SIGKILL)
                raise
            out.seek(0)
            output = out.read() + regress.stopped_note(out_path)
            wall = time.monotonic() - start
            returncode = proc.returncode

    if output.endswith(regress.STOPPED_NOTE):
        return {
            "status": "timeout",
            "verdict": "TIMEOUT",
            "svcomp": None,
            "unmet": [],
            "expect_ok": False,
            "wall": wall,
            "returncode": returncode,
        }

    peak = resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss
    near_limit = memory_limit and peak >= regress.NEAR_LIMIT * (memory_limit << 10)
    if memory_limit and (
        regress.out_of_memory(output)
        or (near_limit and not (output.startswith("VERIFICATION ") or "\nVERIFICATION " in output))
    ):
        return {
            "status": "memout",
            "verdict": "MEMOUT",
            "svcomp": None,
            "unmet": [],
            "expect_ok": False,
            "wall": wall,
            "returncode": returncode,
        }

    verdict = regress.verdict_of(output)
    svcomp = svcomp_verdict_of(output)
    unmet = check_expectations(desc, output)
    return {
        "status": "ok",
        "verdict": verdict,
        "svcomp": svcomp,
        "unmet": unmet,
        "expect_ok": len(unmet) == 0,
        "wall": wall,
        "returncode": returncode,
    }


def _expect_mentions_renamed(expect_entry, rename_map):
    """True when an EXPECT/EXPECT-NOT regex explicitly references a renamed symbol."""
    # Strip "EXPECT: " / "EXPECT-NOT: " prefix.
    _, _, pattern = expect_entry.partition(": ")
    for old_name in rename_map:
        if len(old_name) >= 1 and re.search(
            r'(?<![A-Za-z0-9_])' + re.escape(old_name) + r'(?![A-Za-z0-9_])', pattern
        ):
            return True
    return False


def _expect_mentions_source_loc(expect_entry, test_path):
    """True when an EXPECT/EXPECT-NOT regex hardcodes the original filename or line number."""
    _, _, pattern = expect_entry.partition(": ")
    base = os.path.basename(test_path)
    if base in pattern or re.escape(base) in pattern:
        return True
    if re.search(r'\bline:?[\s+]+\d+\b', pattern):
        return True
    return False


def compare_results(transform, orig, var, test_path, rename_map=None):
    """Return None if variant matches orig, else (kind, summary_string)."""
    if var["status"] != "ok":
        return var["status"], f"orig={orig['verdict']} ({orig['wall']:.2f}s) variant={var['verdict']}"
    orig_v = f"{orig['verdict']}/{orig['svcomp']}" if orig["svcomp"] else orig["verdict"]
    var_v = f"{var['verdict']}/{var['svcomp']}" if var["svcomp"] else var["verdict"]
    if var["verdict"] != orig["verdict"] or var["svcomp"] != orig["svcomp"]:
        return "verdict", f"orig={orig_v} variant={var_v}"
    if var["unmet"]:
        relevant = var["unmet"]
        if transform == "rename" and rename_map:
            relevant = [u for u in relevant if not _expect_mentions_renamed(u, rename_map)]
        elif transform == "split":
            relevant = [u for u in relevant if not _expect_mentions_source_loc(u, test_path)]
        if relevant:
            return "expect", f"orig={orig_v} variant={var_v} unmet={relevant[0]}"
    return None


def run_one_task(task):
    """Worker entrypoint: run baseline + requested transforms for one (test, run_index)."""
    (test_path, run_index, run_label, desc, transforms, binary, clang, timeout, memory_limit) = task
    sources = [test_path] + [os.path.join(os.path.dirname(test_path), f) for f in desc["FILES"].split()]
    run_line = desc["RUN"][run_index - 1].replace("%S", os.path.dirname(test_path))
    run_tokens = run_line.split()

    result = {
        "name": run_label,
        "test": test_path,
        "run_index": run_index,
        "baseline_skipped": None,
        "baseline_wall": 0.0,
        "transforms": {},
    }

    if any(not s.endswith((".c", ".i")) for s in sources):
        result["baseline_skipped"] = "non-C extra files"
        return result

    import contextlib
    import io
    with tempfile.TemporaryDirectory(prefix="vereda-meta-") as tmp:
        try:
            with contextlib.redirect_stderr(io.StringIO()):
                cfg = parse_frontend_run(run_tokens, sources, clang, binary, tmp)
        except SystemExit:
            result["baseline_skipped"] = "unsupported run flags"
            return result

        if cfg["dump_only"]:
            result["baseline_skipped"] = "dump-only test"
            return result

        orig_dir = os.path.join(tmp, "orig")
        os.makedirs(orig_dir)
        try:
            with contextlib.redirect_stderr(io.StringIO()):
                orig_ir, orig_env, orig_extra = compile_sources_to_ll(cfg, sources, orig_dir, timeout)
        except subprocess.TimeoutExpired:
            result["baseline_skipped"] = "compile timeout"
            return result
        if orig_ir is None:
            result["baseline_skipped"] = "compile error"
            return result

        orig_fwd = cfg["forwarded"] + orig_extra
        orig_res = run_binary(
            binary, orig_fwd, orig_ir, desc, test_path, timeout, memory_limit, orig_env
        )
        result["baseline_wall"] = orig_res["wall"]

        if orig_res["status"] != "ok" or not orig_res["expect_ok"] or orig_res["verdict"] == "none":
            reason = (
                orig_res["status"]
                if orig_res["status"] != "ok"
                else "no verdict" if orig_res["verdict"] == "none" else "baseline expect failed"
            )
            result["baseline_skipped"] = reason
            return result

        with open(orig_ir, encoding="utf-8", errors="replace") as f:
            orig_text = f.read()

        for tr in transforms:
            t_start = time.monotonic()
            if tr == "split":
                if len(sources) > 1 or os.path.basename(test_path) == "main.c":
                    result["transforms"][tr] = {
                        "status": "skipped", "reason": "multi-file test",
                        "wall": time.monotonic() - t_start,
                    }
                    continue
                split_ir, split_env, skip_reason = transform_split(
                    sources[0], cfg, tmp, timeout
                )
                if skip_reason:
                    result["transforms"][tr] = {
                        "status": "skipped", "reason": skip_reason,
                        "wall": time.monotonic() - t_start,
                    }
                    continue
                var_res = run_binary(
                    binary, cfg["forwarded"], split_ir, desc, test_path,
                    timeout, memory_limit, split_env,
                )
                diff = compare_results(tr, orig_res, var_res, test_path)
            else:
                rename_map = None
                if tr == "dead-used":
                    new_text, skip_reason = transform_dead_used(orig_text, cfg)
                elif tr == "reorder":
                    new_text, skip_reason = transform_reorder(orig_text)
                elif tr == "rename":
                    new_text, map_or_reason = transform_rename(orig_text, cfg)
                    if new_text is None:
                        skip_reason = map_or_reason
                    else:
                        skip_reason = None
                        rename_map = map_or_reason
                else:
                    raise ValueError(f"unknown transform {tr}")

                if skip_reason:
                    result["transforms"][tr] = {
                        "status": "skipped", "reason": skip_reason,
                        "wall": time.monotonic() - t_start,
                    }
                    continue

                var_ir = os.path.join(tmp, f"{tr}.ll")
                with open(var_ir, "w", encoding="utf-8") as f:
                    f.write(new_text)
                var_res = run_binary(
                    binary, orig_fwd, var_ir, desc, test_path,
                    timeout, memory_limit, orig_env,
                )
                diff = compare_results(tr, orig_res, var_res, test_path, rename_map=rename_map)

            entry = {
                "status": "diff" if diff else "ok",
                "wall": time.monotonic() - t_start,
                "verdict": var_res["verdict"],
                "svcomp": var_res["svcomp"],
                "orig_verdict": orig_res["verdict"],
                "orig_svcomp": orig_res["svcomp"],
            }
            if diff:
                entry["diff_kind"], entry["diff_summary"] = diff
            result["transforms"][tr] = entry

    return result


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument(
        "--transform", action="append", choices=TRANSFORMS, dest="transforms",
        help="transform to apply (repeatable; default: all)",
    )
    parser.add_argument("-R", dest="regex", help="only run tests whose name matches REGEX")
    parser.add_argument("-j", "--jobs", type=int, default=1, help="number of parallel workers")
    parser.add_argument("--bin", help="path to the vereda binary")
    parser.add_argument("--clang", help="path to clang")
    parser.add_argument(
        "--suite", action="append", dest="suites",
        help="suite directory under tests/ (repeatable; default: vereda)",
    )
    parser.add_argument(
        "--timeout", type=float, default=DEFAULT_TIMEOUT,
        help=f"per-run timeout in seconds (default: {DEFAULT_TIMEOUT:g})",
    )
    parser.add_argument(
        "--memory-limit", type=int, default=DEFAULT_MEMORY_LIMIT,
        help=f"per-run address-space limit in MB (default: {DEFAULT_MEMORY_LIMIT})",
    )
    parser.add_argument("--json", dest="json_path", help="write detailed JSON report to PATH")
    parser.add_argument(
        "--verdict-baseline", metavar="PATH",
        help="fail only on verdict differences absent from PATH, reporting all other differences",
    )
    parser.add_argument("-v", "--verbose", action="store_true", help="print summary stats to stderr")
    parser.add_argument("paths", nargs="*", help="optional test files or directories")
    args = parser.parse_args(argv)

    transforms = list(dict.fromkeys(args.transforms)) if args.transforms else list(TRANSFORMS)
    suites = args.suites or ["vereda"]
    binary = os.path.abspath(args.bin or vereda.find_binary())
    clang = args.clang or vereda.find_clang(binary)
    if os.path.exists(clang):
        clang = os.path.abspath(clang)

    name_re = re.compile(args.regex) if args.regex else None
    tests = discover_tests(suites, args.paths)

    tasks = []
    for path in tests:
        desc = regress.parse(path)
        if desc["MODE"] != "CORE" or desc["BUILTIN"]:
            continue
        base_name = test_id(path)
        for run_index in range(1, len(desc["RUN"]) + 1):
            label = regress.run_name(base_name, run_index)
            if name_re and not name_re.search(label):
                continue
            tasks.append((
                path, run_index, label, desc, transforms,
                binary, clang, args.timeout, args.memory_limit,
            ))

    wall_start = time.monotonic()
    results = []
    diffs = []
    jobs = max(1, args.jobs)

    known = set()
    if args.verdict_baseline:
        with open(args.verdict_baseline, encoding="utf-8") as f:
            known = {line.strip() for line in f if line.strip() and not line.startswith("#")}

    def collect(res):
        results.append(res)
        for tr, entry in res["transforms"].items():
            if entry["status"] != "diff":
                continue
            kind = entry["diff_kind"]
            line = f"{tr} {res['name']}: [{kind}] {entry['diff_summary']}"
            if not args.verdict_baseline or (kind == "verdict" and line not in known):
                diffs.append(line)
                print(line, flush=True)
            else:
                print(f"Reported only: {line}", flush=True)

    if jobs == 1:
        for task in tasks:
            collect(run_one_task(task))
    else:
        with concurrent.futures.ProcessPoolExecutor(max_workers=jobs) as pool:
            for res in pool.map(run_one_task, tasks, chunksize=4):
                collect(res)

    total_wall = time.monotonic() - wall_start
    summary = {
        "total_tasks": len(tasks),
        "baseline_skipped": sum(1 for r in results if r["baseline_skipped"]),
        "baseline_cpu_wall_sum": sum(r["baseline_wall"] for r in results),
        "total_wall": total_wall,
        "transforms": {},
    }
    for tr in transforms:
        ran = ok = skipped = diff_verdict = diff_expect = diff_other = 0
        tr_wall_sum = 0.0
        skip_reasons = {}
        for r in results:
            tr_res = r["transforms"].get(tr)
            if not tr_res:
                continue
            tr_wall_sum += tr_res["wall"]
            if tr_res["status"] == "skipped":
                skipped += 1
                reason = tr_res["reason"]
                skip_reasons[reason] = skip_reasons.get(reason, 0) + 1
            elif tr_res["status"] == "ok":
                ran += 1
                ok += 1
            else:
                ran += 1
                kind = tr_res["diff_kind"]
                if kind == "verdict":
                    diff_verdict += 1
                elif kind == "expect":
                    diff_expect += 1
                else:
                    diff_other += 1
        summary["transforms"][tr] = {
            "ran": ran,
            "ok": ok,
            "skipped": skipped,
            "skip_reasons": skip_reasons,
            "diff_verdict": diff_verdict,
            "diff_expect": diff_expect,
            "diff_other": diff_other,
            "wall_sum": tr_wall_sum,
        }

    if args.json_path:
        with open(args.json_path, "w", encoding="utf-8") as f:
            json.dump({"summary": summary, "results": results}, f, indent=2)

    if args.verbose:
        print(
            f"Summary: {summary['total_tasks']} runs, "
            f"{summary['baseline_skipped']} baseline-skipped, "
            f"{total_wall:.1f}s wall",
            file=sys.stderr,
        )
        for tr in transforms:
            st = summary["transforms"][tr]
            print(
                f"  {tr}: ran={st['ran']} ok={st['ok']} skipped={st['skipped']} "
                f"diff_verdict={st['diff_verdict']} diff_expect={st['diff_expect']} "
                f"diff_other={st['diff_other']} sum={st['wall_sum']:.1f}s "
                f"skips={st['skip_reasons']}",
                file=sys.stderr,
            )

    if args.verdict_baseline:
        for tr, stats in summary["transforms"].items():
            if not stats["ran"]:
                print(f"No comparisons ran for {tr}", file=sys.stderr)
                return 1
        print(f"New verdict differences: {len(diffs)}", file=sys.stderr)

    return 1 if diffs else 0


if __name__ == "__main__":
    sys.exit(main())
