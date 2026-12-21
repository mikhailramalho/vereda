#!/usr/bin/env python3
"""Front-end vereda.py: compiles C or Rust to LLVM bitcode and runs the
verifier binary on it. Only front-end flags are defined here; every other
argument is forwarded to the binary unchanged, so each flag lives in one
place. Inputs are recognised by extension (.c .i .rs .ll .bc)."""
import argparse
import fcntl
import glob
import hashlib
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE_EXTS = (".c", ".i", ".rs")
# A linemarker, '# 12 "foo.c" 1' or '#line 12 "foo.c"', as gcc -E and clang -E
# write them.
LINEMARKER = re.compile(rb"^[ \t]*#[ \t]*(?:line[ \t]+)?[0-9]+\b.*$", re.MULTILINE)
PREPROCESSED_C = re.compile(rb'^[ \t]*#[ \t]*[0-9]+[ \t]+"<(?:built-in|command-line)>"',
                            re.MULTILINE)
IR_EXTS = (".ll", ".bc")
# Sysroot crates whose bodies are not linked into a Rust program. std's pull
# in the whole runtime through lang_start_internal, which main does not run,
# and the binary knows its exits and panics by name; compiler_builtins
# defines sqrt, floor and the like, which the binary models itself;
# panic_unwind defines what panic_abort does; test and proc_macro are no part
# of a program.
RUST_STD_SKIP = {"std", "compiler_builtins", "panic_unwind", "test", "proc_macro"}

CLANG_FLAGS = [
    "-g", "-emit-llvm", "-c",
    # -O1's front end with no LLVM passes: unlike -O0, clang then emits the
    # body of an inline-only definition (C11 6.7.4p7: `inline` without
    # `extern`, or glibc's gnu_inline) as available_externally, instead of
    # leaving a call to a function with no body. The other flags undo the
    # rest of what -O1 changes in the front end, so that the IR is -O0's
    # but for llvm.expect, which the binary lowers, and the lifetime markers,
    # which end a local's life where its block or function ends.
    "-O1", "-Xclang", "-disable-llvm-passes",
    "-fno-strict-aliasing", "-U__OPTIMIZE__", "-D__NO_INLINE__",
    # Optimizing, clang shares one trap per sanitizer check kind in a function,
    # which loses each check's line.
    "-fno-sanitize-merge",
    # C11 lets the compiler assume loops without side effects terminate;
    # clang would mark them mustprogress and the binary rejects that.
    "-fno-finite-loops",
    # The names clang gives blocks (if.then, while.end) tell which source
    # condition a branch decides and which way, for the witness's branching
    # waypoints.
    "-fno-discard-value-names",
    # The C type of each function and indirect call, as metadata: the
    # binary dispatches an indirect call only to functions of its type.
    "-fexperimental-call-graph-section",
    # Old C, as SV-COMP's CIL and kernel sources are: clang 15 and later make
    # these hard errors. ESBMC relaxes the same set (clang_c_language.cpp).
    "-Wno-error=implicit-function-declaration",
    "-Wno-int-conversion",
    "-Wno-incompatible-pointer-types",
    "-Wno-incompatible-function-pointer-types",
    "-Wno-unknown-attributes",
    "-fbracket-depth=1024",
]

# The checks clang's sanitizers insert, each under its own flag. They trap
# into llvm.ubsantrap, which the binary takes as a failed check. Unsigned
# arithmetic wraps by definition (C11 6.2.5p9), so its flag has no ub- prefix.
SANITIZERS = {
    "--ub-signed-overflow-check": "signed-integer-overflow",
    "--unsigned-overflow-check": "unsigned-integer-overflow",
    "--ub-shift-check": "shift",
}
# --overflow-check: both. ESBMC's checks signed overflow, shifts and
# float-to-integer conversions instead (tests/import_esbmc.py maps it).
OVERFLOW = ("--ub-signed-overflow-check", "--unsigned-overflow-check")
# --ub-checks: every opt-in undefined-behaviour check, two of the above and
# five of the binary's. Unsigned overflow is defined.
UB_CHECKS = ("--ub-signed-overflow-check", "--ub-shift-check", "--ub-float-cast-overflow-check",
             "--ub-count-zero-check", "--ub-alignment-check", "--ub-uninit-check", "--ub-data-race-check")
# SV-COMP property formula -> (the binary's --property, sanitizers). Signed
# overflow and shifts: SV-COMP's no-overflow counts a left shift of an int
# into or past its sign bit (byte_add, soft_float, display-bit), and on the
# non-Juliet NoOverflows tasks clang's whole shift check, negative operands
# and amounts included, adds no wrong FALSE (#664).
PROPERTIES = {
    "G ! data-race": ("no-data-race", []),
    "G ! call(reach_error())": ("unreach-call", []),
    "G ! overflow": ("no-overflow", ["signed-integer-overflow", "shift"]),
    "F end": ("termination", []),
    # valid-memsafety's three checks: the binary answers FALSE_FREE,
    # FALSE_DEREF or FALSE_MEMTRACK, and TRUE for no violation. memtrack
    # misses a lost object that only other lost objects point to (#32).
    frozenset({"G valid-free", "G valid-deref", "G valid-memtrack"}): ("valid-memsafety", []),
    "G valid-memcleanup": ("valid-memcleanup", []),
}
CHECK = re.compile(r"CHECK\(\s*init\((\w+)\(\)\)\s*,\s*LTL\((.*)\)\s*\)")

# glibc's <assert.h> declares __assert_fail noreturn, so clang puts unreachable
# after the call; when the condition folds to false the code after it is dead.
# Under --multi-property the path must go on past the assertion failure, so
# vereda.py writes this header ahead of the system one. It includes glibc's
# header (keeping static_assert, __ASSERT_FUNCTION, NDEBUG handling), then
# redefines assert to call __assert_fail through a declaration that has no
# noreturn attribute.
ASSERT_HEADER = r"""#include_next <assert.h>
#ifndef NDEBUG
#undef assert
extern void __vereda_assert_fail(const char *__restrict, const char *__restrict,
    unsigned int, const char *__restrict)
    __asm__("__assert_fail");
#define assert(expr) ((void)sizeof((expr) ? 1 : 0), __extension__({ \
    if (expr) ; else __vereda_assert_fail(#expr, __FILE__, __LINE__, __ASSERT_FUNCTION); }))
#endif
"""


# Exit code of an error rather than a verdict, as the binary and ESBMC use;
# 1 is VERIFICATION FAILED only.
ERROR_EXIT = 6


class Stopped(Exception):
    """A SIGTERM or SIGHUP, raised so that the temporary directory is removed."""


def stop(signum, _frame):
    raise Stopped(signum)


LOCK = ".lock"


def remove_stale_temporaries():
    """Remove the temporary directories of runs that a SIGKILL stopped.

    A live run holds a lock on its directory's lock file; the kernel drops it
    when the run dies. A process id would not do: a run in another process
    id namespace (a sandbox) sees other runs' ids as missing.
    """
    for path in glob.glob(os.path.join(tempfile.gettempdir(), "vereda-py-*-*")):
        try:
            if os.stat(path).st_uid != os.getuid():
                continue
            # A run creates its lock file before it locks it: a directory
            # made in the last minute may belong to a run between the two.
            if time.time() - os.stat(path).st_mtime < 60:
                continue
            if os.path.exists(os.path.join(path, LOCK)):
                with open(os.path.join(path, LOCK), "rb") as lock:
                    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            elif time.time() - os.stat(path).st_mtime < 86400:
                # Left by a vereda.py older than the lock.
                continue
        except OSError:
            continue  # held by a live run, or gone
        shutil.rmtree(path, ignore_errors=True)


def fail(message):
    print(message, file=sys.stderr)
    sys.exit(ERROR_EXIT)


def read_property(path):
    """(entry function, the binary's --property, sanitizers) for an SV-COMP
    property file. Exits on a property the binary cannot check."""
    with open(path, encoding="utf-8") as f:
        checks = [CHECK.fullmatch(line.strip()) for line in f if line.strip()]
    if not checks or not all(checks) or len({c.group(1) for c in checks}) != 1:
        fail(f"vereda.py: unsupported property file {path}")
    formulas = frozenset(" ".join(c.group(2).split()) for c in checks)
    formula = next(iter(formulas)) if len(formulas) == 1 else formulas
    if formula not in PROPERTIES:
        fail(f"vereda.py: unsupported property in {path}; "
             "supported: unreach-call, no-overflow, termination, valid-memsafety, valid-memcleanup, no-data-race")
    return (checks[0].group(1),) + PROPERTIES[formula]


def boolean(arg):
    """The value of a --flag or --flag=<bool> argument, as LLVM's
    cl::opt<bool> parses it."""
    name, _, value = arg.partition("=")
    if value in ("", "true", "TRUE", "True", "1"):
        return True
    if value in ("false", "FALSE", "False", "0"):
        return False
    return fail(f"vereda.py: {name} takes true or false, not '{value}'")


def find_binary():
    for candidate in (os.path.join(HERE, "vereda"),
                      os.path.join(HERE, "build", "vereda"),
                      shutil.which("vereda")):
        if candidate and os.access(candidate, os.X_OK):
            return candidate
    fail("vereda.py: verifier binary not found; pass --bin")


def find_rustc(binary):
    """Compiler selected by CMake, or rustc on PATH for an unpacked tool."""
    path = os.path.join(os.path.dirname(os.path.abspath(binary)), "rustc-path.txt")
    if os.path.isfile(path):
        with open(path, encoding="utf-8") as f:
            return f.read().strip()
    return "rustc"


def find_clang(binary):
    """Prefer the compiler belonging to the LLVM selected at configure time."""
    binary = shutil.which(binary) or binary
    path = os.path.join(os.path.dirname(os.path.abspath(binary)), "clang-path.txt")
    if os.path.isfile(path):
        with open(path, encoding="utf-8") as f:
            return f.read().strip()
    return "clang"


def check_clang(clang, banner):
    expected = re.search(r"\bLLVM (\d+)\.", banner)
    try:
        version = subprocess.run([clang, "--version"], capture_output=True, text=True, check=False)
    except OSError as error:
        fail(f"vereda.py: cannot run clang {clang}: {error}; pass --clang <path> or set CLANG")
    actual = re.search(r"\bclang version (\d+)\.", version.stdout)
    if version.returncode or not actual or not expected or actual[1] != expected[1]:
        required = expected[1] if expected else "the verifier's LLVM version"
        found = actual[1] if actual else "unknown"
        fail(f"vereda.py: incompatible clang {clang} (version {found}); needs clang {required} "
             "matching the verifier; pass --clang <path> or set CLANG")


def physical_lines(source, tmp):
    """The file to compile for a C input, and the clang flags it needs.
    clang takes a linemarker's file and line as the location of what follows,
    but traces and witnesses for preprocessed inputs use their physical lines.
    Blank the markers in a temporary copy, and map its debug path to the
    original input. Some preprocessed regression inputs have a .c suffix."""
    with open(source, "rb") as f:
        text = f.read()
    if not source.endswith(".i") and not PREPROCESSED_C.search(text):
        return source, []
    stripped, count = LINEMARKER.subn(b"", text)
    if not count:
        return source, []
    copy = os.path.join(tmp, os.path.basename(source))
    with open(copy, "wb") as f:
        f.write(stripped)
    return copy, ["-fdebug-prefix-map=" + copy + "=" + source]


def dropped(origin, reason):
    print(f"vereda.py: Dropped witness {origin}: {reason}", file=sys.stderr)


def loop_invariants(path, source):
    """Yield the C loop claims for one translation unit, with one-based YAML indices."""
    try:
        import yaml
    except ImportError:
        fail("vereda.py: --invariant-witness requires PyYAML")
    try:
        with open(path, "rb") as stream:
            entries = yaml.safe_load(stream)
    except yaml.YAMLError as error:
        fail(f"vereda.py: invalid YAML in {path}: {error}")
    if not isinstance(entries, list):
        fail(f"vereda.py: expected a YAML witness sequence in {path}")
    for n, entry in enumerate(entries, 1):
        if not isinstance(entry, dict) or entry.get("entry_type") != "invariant_set":
            continue
        if not isinstance(entry.get("content"), list):
            dropped(f"entry {n}", "expected a content sequence")
            continue
        for j, item in enumerate(entry["content"], 1):
            origin = f"entry {n} claim {j}"
            inv = item.get("invariant") if isinstance(item, dict) else None
            if not isinstance(inv, dict) or inv.get("type") != "loop_invariant":
                dropped(origin, "not a loop invariant")
                continue
            if inv.get("format") != "c_expression":
                dropped(origin, "unsupported invariant format")
                continue
            loc, value = inv.get("location"), inv.get("value")
            if not isinstance(loc, dict) or not isinstance(value, str):
                dropped(origin, "invalid location or expression")
                continue
            name = loc.get("file_name")
            if not isinstance(name, str) or os.path.basename(name) != os.path.basename(source):
                dropped(origin, "file does not match input")
                continue
            yield origin, loc, value


class MacroLoop(ValueError):
    def __init__(self, offset, function):
        self.offset, self.function = offset, function


def source_tokens(text, start):
    """C punctuation/literals with physical offsets, after line splicing.
    Comments and quoted punctuation must not delimit an empty for condition."""
    logical, positions = bytearray(), []
    i = start
    while i < len(text):
        splice = re.match(rb"\\\r?\n", text[i:i+3])
        if splice:
            i += splice.end()
        else:
            logical.append(text[i])
            positions.append(i)
            i += 1
    for token in re.finditer(rb'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|[^\s]',
                             logical, re.S):
        word = token.group()
        if word.startswith((b"/*", b"//")):
            continue
        yield word, positions[token.start()], positions[token.end() - 1] + 1


def splice_loop_marker(text, tree, loc, value):
    """Insert at a while/for condition, or before a do body. Each prefix
    leaves the original statement and its closing delimiters intact."""
    lines = [0] + [m.end() for m in re.finditer(b"\n", text)]
    line, col = loc.get("line"), loc.get("column")
    if type(line) is not int or type(col) is not int or not 1 <= line <= len(lines):
        raise ValueError("invalid line or column")
    offset = lines[line - 1] + col - 1
    if col <= 0 or offset >= (lines[line] if line < len(lines) else len(text)):
        raise ValueError("invalid column")

    matches = []
    pending = [(tree, None)]
    while pending:
        node, function = pending.pop()
        kind, children = node.get("kind"), node.get("inner", [])
        if kind == "FunctionDecl":
            function = node.get("name")
        pending.extend((child, function) for child in children)
        index = {"WhileStmt": 0, "ForStmt": 2, "DoStmt": 0}.get(kind)
        if index is None or index >= len(children) or loc.get("function", function) != function:
            continue
        begin = node["range"]["begin"]
        begin = begin.get("expansionLoc", begin)
        if "offset" not in begin or "includedFrom" in begin:
            continue
        first = children[index].get("range", {}).get("begin", {})
        expansion = first.get("expansionLoc", first)
        if "expansionLoc" in node["range"]["begin"] and offset in (
                begin["offset"], expansion.get("offset")):
            raise MacroLoop(begin["offset"], function)
        if kind == "DoStmt" and loc.get("function", function) == function:
            begin = node.get("range", {}).get("begin", {})
            # Only a literal main-file keyword has an unambiguous insertion
            # point. In particular, never insert inside a macro spelling.
            start = begin.get("offset")
            if (start == offset and "includedFrom" not in begin and
                    begin.get("tokLen") == 2 and text[start:start + 2] == b"do"):
                # The always-true if visits the marker before the body,
                # outside its declaration scope, including on first entry.
                matches.append((start + 2, f" if ((__vereda_marker(({value})), 1)) "))
            continue
        if kind == "ForStmt" and not first:
            # A missing condition is true. Find its slot with C tokens,
            # ignoring semicolons in strings and comments and nested parens.
            pos = begin["offset"]
            depth = 0
            for word, _, stop in source_tokens(text, pos):
                if word in (b"(", b"{", b"["):
                    depth += 1
                elif word in (b")", b"}", b"]"):
                    depth -= 1
                elif word == b";" and depth == 1:
                    if offset == pos:
                        return text[:stop] + f" __vereda_marker(({value})), 1".encode() + text[stop:]
                    break
        first = first.get("expansionLoc", first)
        if any("offset" not in p or "includedFrom" in p for p in (begin, first)):
            continue
        start = first["offset"]
        if offset in (begin["offset"], start):
            matches.append((start, f"__vereda_marker(({value})), "))
    if len(matches) == 1:
        start, prefix = matches[0]
        return text[:start] + prefix.encode() + text[start:]
    raise ValueError("location is not a supported loop or condition")


def clang_command(args, flags, mapping):
    return ([args.clang] + CLANG_FLAGS + flags + mapping + ["-I" + d for d in args.I]
            + ["-D" + d for d in args.D])


def clang_tree(cmd, source):
    syntax = [arg for arg in cmd if arg not in ("-c", "-emit-llvm")]
    ast = subprocess.run(syntax + ["-fsyntax-only", "-Xclang", "-ast-dump=json", source],
                         stdout=subprocess.PIPE, check=False)
    if ast.returncode:
        raise ValueError("clang rejected the source")
    return json.loads(ast.stdout)


def integer_bounds(node, long_bits):
    info = node.get("type", {})
    spelling = info.get("desugaredQualType", info.get("qualType", ""))
    bits = (128 if "__int128" in spelling else 64 if "long long" in spelling
            else long_bits if "long" in spelling else 16 if "short" in spelling
            else 8 if "char" in spelling else 1 if spelling == "_Bool" else 32)
    unsigned = "unsigned" in spelling or spelling == "_Bool"
    return (0, (1 << bits) - 1) if unsigned else (-(1 << (bits - 1)), (1 << (bits - 1)) - 1)


def integer_constant(node, long_bits):
    """Evaluate integer constant arithmetic without treating C overflow as math."""
    kind, children = node.get("kind"), node.get("inner", [])
    low, high = integer_bounds(node, long_bits)

    def converted(value):
        if value is None:
            return None
        if low == 0:
            return value % (high + 1)
        return value if low <= value <= high else None

    if kind in ("IntegerLiteral", "CharacterLiteral", "ConstantExpr") and "value" in node:
        return int(node["value"])
    if kind in ("ParenExpr", "ImplicitCastExpr", "CStyleCastExpr") and len(children) == 1:
        if kind != "ParenExpr" and node.get("castKind") not in (
                "NoOp", "IntegralCast", "IntegralToBoolean", "LValueToRValue"):
            return None
        value = integer_constant(children[0], long_bits)
        if node.get("castKind") == "IntegralToBoolean" and value is not None:
            return int(bool(value))
        return converted(value)
    values = [integer_constant(child, long_bits) for child in children]
    if any(value is None for value in values):
        return None
    if kind == "UnaryOperator" and len(values) == 1:
        value = values[0]
        operation = {"+": lambda: value, "-": lambda: -value,
                     "~": lambda: ~value, "!": lambda: int(not value)}.get(node.get("opcode"))
        return converted(operation()) if operation else None
    if kind == "BinaryOperator" and len(values) == 2:
        left, right = values
        opcode = node.get("opcode")
        if opcode in ("/", "%"):
            operand_low, _ = integer_bounds(children[0], long_bits)
            if right == 0 or (operand_low < 0 and left == operand_low and right == -1):
                return None
            quotient = (abs(left) // abs(right)) * (-1 if (left < 0) != (right < 0) else 1)
            return converted(quotient if opcode == "/" else left - quotient * right)
        if opcode in ("<<", ">>"):
            operand_low, operand_high = integer_bounds(children[0], long_bits)
            bits = operand_high.bit_length() + (operand_low < 0)
            if not 0 <= right < bits or left < 0:
                return None
            return converted(left << right if opcode == "<<" else left >> right)
        operation = {"+": lambda: left + right, "-": lambda: left - right,
                     "*": lambda: left * right, "&": lambda: left & right,
                     "|": lambda: left | right, "^": lambda: left ^ right,
                     "==": lambda: int(left == right), "!=": lambda: int(left != right),
                     "<": lambda: int(left < right), "<=": lambda: int(left <= right),
                     ">": lambda: int(left > right), ">=": lambda: int(left >= right),
                     "&&": lambda: int(bool(left) and bool(right)),
                     "||": lambda: int(bool(left) or bool(right))}.get(opcode)
        return converted(operation()) if operation else None
    return None


def check_marker(tree, long_bits=64):
    # Reject these before promotion or folding can erase the offending operation.
    pending = [tree]
    while pending:
        node = pending.pop()
        children = node.get("inner", [])
        pending.extend(children)
        if node.get("kind") != "CallExpr" or len(children) != 2:
            continue
        callee = children[0]
        while callee.get("kind") == "ImplicitCastExpr":
            callee = callee["inner"][0]
        if callee.get("referencedDecl", {}).get("name") != "__vereda_marker":
            continue
        args = [children[1]]
        while args:
            arg = args.pop()
            if arg.get("kind") in ("CallExpr", "CompoundAssignOperator", "StmtExpr") or \
                    arg.get("opcode") in ("=", "++", "--"):
                raise ValueError("side effect or call in expression")
            if arg.get("opcode") in ("/", "%"):
                operands = arg.get("inner", [])
                divisor = integer_constant(operands[1], long_bits) if len(operands) == 2 else None
                minimum, _ = integer_bounds(arg, long_bits)
                # Signed division and remainder both overflow at MIN / -1.
                numerator = integer_constant(operands[0], long_bits) if operands else None
                if divisor is None or divisor == 0 or (minimum < 0 and divisor == -1 and
                                                       (numerator is None or numerator == minimum)):
                    raise ValueError("potentially undefined division or remainder")
            args.extend(arg.get("inner", []))
        return
    raise ValueError("missing marker call")


def expanded_loop_marker(cmd, text, source, prefix, macro, value, tmp):
    """Expand the claim at the macro's original preprocessing context, then
    type-check it at the expanded loop entry. No expanded program is verified."""
    line = text[:macro.offset].count(b"\n") + 1
    col = macro.offset - text.rfind(b"\n", 0, macro.offset)
    number = 0
    while True:
        begin = f"__vereda_claim_begin_{number}".encode()
        end = f"__vereda_claim_end_{number}".encode()
        if all(name not in text and name not in value.encode() for name in (begin, end)):
            break
        number += 1
    restore = f'\n# {line} {json.dumps(source)}\n'.encode() + b" " * (col - 1)
    raw = os.path.join(tmp, "expand-marker.c")
    expanded = os.path.join(tmp, "expanded-marker.i")
    with open(raw, "wb") as stream:
        stream.write(b"#undef " + begin + b"\n#undef " + end + b"\n" + prefix
                     + text[:macro.offset] + begin + b"(" + value.encode() + b")" + end
                     + restore + text[macro.offset:])
    preprocess = [arg for arg in cmd if arg not in ("-c", "-emit-llvm")]
    if subprocess.run(preprocess + ["-E", raw, "-o", expanded], check=False).returncode:
        raise ValueError("clang rejected the macro expansion")
    with open(expanded, "rb") as stream:
        output = stream.read()
    starts = list(re.finditer(rb"\b" + begin + rb"\b", output))
    ends = list(re.finditer(rb"\b" + end + rb"\b", output))
    if len(starts) != 1 or len(ends) != 1 or starts[0].end() >= ends[0].start():
        raise ValueError("ambiguous expanded claim boundaries")
    expression = output[starts[0].end():ends[0].start()].decode()
    output = output[:starts[0].start()] + output[ends[0].end():]
    with open(expanded, "wb") as stream:
        stream.write(output)
    tree = clang_tree(cmd, expanded)

    # Linemarkers recover physical spans belonging to the macro's source line.
    # Expansion can place other statements before the keyword on that line.
    spans, file, logical, offset = [], None, 1, 0
    for physical in output.splitlines(keepends=True):
        marker = re.match(rb'^\s*#\s*(\d+)\s+("(?:\\.|[^"\\])*")', physical)
        if marker:
            logical = int(marker[1])
            file = json.loads(marker[2])
        else:
            if file and os.path.basename(file) == os.path.basename(source) and logical == line:
                spans.append((offset, offset + len(physical)))
            logical += 1
        offset += len(physical)
    matches, pending = [], [(tree, None)]
    while pending:
        node, function = pending.pop()
        if node.get("kind") == "FunctionDecl":
            function = node.get("name")
        pending.extend((child, function) for child in node.get("inner", []))
        at = node.get("range", {}).get("begin", {}).get("offset", -1)
        if (node.get("kind") in ("WhileStmt", "ForStmt", "DoStmt") and
                function == macro.function and any(a <= at < b for a, b in spans)):
            matches.append(at)
    if len(matches) != 1:
        raise ValueError("ambiguous expanded loop location")
    at = matches[0]
    physical_line = output[:at].count(b"\n") + 1
    physical_col = at - output.rfind(b"\n", 0, at)
    marked = splice_loop_marker(output, tree, dict(line=physical_line, column=physical_col,
                                function=macro.function), expression)
    # The original loop's debug start is the macro invocation, even when its
    # expansion emits a declaration or an enclosing statement before the loop.
    return marked[:at] + restore + marked[at:]


def compile_markers(args, flags, source, tmp, run):
    # Compile independently so a malformed or target-specific claim cannot
    # suppress its siblings. Only the unmodified module is ever verified.
    compiled, mapping = physical_lines(source, tmp)
    # Sanitizers belong to the verified program. A candidate is a pure,
    # separately checked expression, not an instrumented execution path.
    flags = [f for f in flags if not f.startswith(("-fsanitize", "-fno-sanitize"))]
    cmd = clang_command(args, flags, mapping)
    with open(compiled, "rb") as f:
        text = f.read()
    tree = clang_tree(cmd, compiled)
    cmd += ["-iquote", os.path.dirname(os.path.abspath(source))]
    copy = os.path.join(tmp, "marked" + os.path.splitext(source)[1])
    # Restore the original line numbers and filename for debug matching.
    prefix = f'extern void __vereda_marker(_Bool);\n# 1 {json.dumps(source)}\n'.encode()
    for i, (origin, loc, value) in enumerate(loop_invariants(args.invariant_witness, source)):
        try:
            try:
                marked = prefix + splice_loop_marker(text, tree, loc, value)
                copy = os.path.join(tmp, "marked" + os.path.splitext(source)[1])
            except MacroLoop as macro:
                marked = expanded_loop_marker(cmd, text, source, prefix, macro, value, tmp)
                copy = os.path.join(tmp, "marked.i")
            with open(copy, "wb") as f:
                f.write(marked)
            check_marker(clang_tree(cmd, copy), 32 if args.m32 and not args.m64 else 64)
            ir = os.path.join(tmp, f"marker-{i}.bc")
            if run(cmd + [copy, "-o", ir]):
                raise ValueError("clang rejected the expression")
            yield f"--invariant-markers={origin}:{ir}"
        except ValueError as error:
            dropped(origin, error)


def mentions(path, word):
    """Whether the text of the file at path holds word. Its bytes are searched:
    decoding a large input first took longer than reading it."""
    with open(path, "rb") as f:
        return word.encode() in f.read()


def llvm_tool(clang, name):
    """An LLVM tool from the directory clang itself lives in."""
    resolved = shutil.which(clang) or clang
    return os.path.join(os.path.dirname(os.path.realpath(resolved)), name)


def rust_std_bitcode(args, run):
    """One module holding the bodies of the precompiled Rust library, or None
    with a warning. The sysroot's rlibs carry each crate's LLVM bitcode in the
    .llvmbc section of their objects (rustc keeps it there for LTO). A
    program's IR only declares the library functions rustc did not instantiate
    in it, such as Vec's growth path, and a shared generic instance lives in
    whichever crate first needed it (RawVecInner's in gimli), so every crate
    but RUST_STD_SKIP is taken. Extracting them takes seconds, so the module
    is kept beside the binary, named by the compiler's path and version."""
    key = hashlib.sha256((os.path.realpath(shutil.which(args.rustc) or args.rustc) + "\n"
                          + args.rustc_version).encode()).hexdigest()[:16]
    directory = os.path.dirname(os.path.abspath(args.bin))
    cache = os.path.join(directory, f"rust-std-{key}.bc")
    try:
        ar, objcopy, link = (llvm_tool(args.clang, name)
                             for name in ("llvm-ar", "llvm-objcopy", "llvm-link"))
        if not os.access(link, os.X_OK):
            raise OSError(f"no {link}")
        if os.path.isfile(cache):
            return cache
        libdir = subprocess.run([args.rustc, "--print", "target-libdir"], capture_output=True,
                                text=True, check=True).stdout.strip()
        with tempfile.TemporaryDirectory(dir=directory) as tmp:
            modules = []
            for rlib in sorted(glob.glob(os.path.join(libdir, "lib*.rlib"))):
                crate = os.path.basename(rlib)[3:].rpartition("-")[0]
                if crate in RUST_STD_SKIP:
                    continue
                members = os.path.join(tmp, crate)
                os.mkdir(members)
                subprocess.run([ar, "x", "--output=" + members, rlib], check=True)
                for obj in sorted(glob.glob(os.path.join(members, "*.o"))):
                    # An object built from C or assembly has no bitcode.
                    if subprocess.run([objcopy, "--dump-section", f".llvmbc={obj}.bc", obj,
                                       os.devnull], stderr=subprocess.DEVNULL,
                                      check=False).returncode == 0:
                        modules.append(obj + ".bc")
            merged = os.path.join(tmp, "std.bc")
            if not modules or run([link] + modules + ["-o", merged]) != 0:
                raise OSError(f"no usable bitcode in the rlibs of {libdir}")
            os.replace(merged, cache)  # atomic: runs in parallel build the same file
    except (OSError, subprocess.CalledProcessError) as error:
        print(f"vereda.py: warning: no Rust standard library bodies ({error}); "
              "calls into the precompiled library stay bodyless", file=sys.stderr)
        return None
    return cache


def ast_declarations(stream):
    """Decode one member of Clang's translation-unit inner array at a time."""
    # Clang 23 prints each top-level member on its own indented lines.
    # Decode complete JSON objects, including nested scopes, and fail closed
    # on unexpected framing. A name filter would lose declaration order.
    for line in stream:
        if line == b'  "inner": [\n':
            break
    else:
        raise ValueError("missing translation unit")
    member = bytearray()
    for line in stream:
        if line == b"    },\n" or line == b"    }\n":
            member.extend(b"}")
            yield json.loads(member)
            member.clear()
            if line == b"    }\n":
                if stream.read().strip() != b"]\n}":
                    raise ValueError("unexpected translation unit trailer")
                return
        else:
            member.extend(line)
    raise ValueError("incomplete translation unit")


def witness_declarations(cmd, path, source):
    """Release all AST storage before launching the verifier."""
    try:
        pid = os.fork()
    except OSError:
        return None
    if pid == 0:
        status = 1
        try:
            if write_witness_declarations(cmd, path, source):
                status = 0
        finally:
            os._exit(status)
    return path if os.waitpid(pid, 0)[1] == 0 else None


def write_race_sites(command, source, path):
    """Map Clang debug positions to enclosing C statements and full expressions.

    LLVM can locate a store at the assignment operator. The YAML target
    instead names the first token of the enclosing evaluation. Count physical
    lines in the same linemarker-stripped input that Clang compiled.
    """
    import bisect

    cmd = [a for a in command if a not in ("-c", "-S", "-emit-llvm")]
    cmd += ["-fsyntax-only", "-Xclang", "-ast-dump=json"]
    with open(command[-1], "rb") as f:
        starts = [0] + [m.end() for m in re.finditer(b"\n", f.read())]

    def position(point):
        point = point.get("expansionLoc", point)
        if "includedFrom" in point or "offset" not in point:
            return None
        offset = point["offset"]
        line = bisect.bisect_right(starts, offset)
        return line, offset - starts[line - 1] + 1

    sites = []
    with subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL) as clang:
        for decl in ast_declarations(clang.stdout):
            if decl.get("kind") != "FunctionDecl" or not position(decl.get("loc", {})):
                continue
            pending = [decl]
            while pending:
                node = pending.pop()
                kind = node.get("kind")
                children = node.get("inner", [])
                pending.extend(children)
                if kind in ("CompoundStmt", "IfStmt", "ReturnStmt", "VarDecl",
                            "ForStmt", "DoStmt", "WhileStmt", "SwitchStmt"):
                    candidates = children
                elif kind in ("LabelStmt", "CaseStmt", "DefaultStmt"):
                    candidates = children[-1:]
                else:
                    continue
                for child in candidates:
                    if child.get("kind") in ("DeclStmt", "CompoundStmt"):
                        continue
                    span = child.get("range", {})
                    start = position(span.get("begin", {}))
                    end = position(span.get("end", {}))
                    if start and end:
                        sites.append((*start, *end))
    if not clang.returncode:
        with open(path, "a", encoding="utf-8") as output:
            for span in sites:
                print(*span, source, file=output)


def write_witness_declarations(cmd, path, source):
    """File-scope objects declared before each function definition.

    Use the same Clang arguments, including the target, macros and includes.
    Preserve compilation-unit and linkage identity across llvm-link renaming.
    Omit potential local conflicts even when optimization erased their IR.
    """
    # Use syntax-only commands independently of the compilation output format.
    cmd = [arg for arg in cmd if arg not in ("-c", "-S", "-emit-llvm")]
    try:
        # A declaration alone cannot make an object-like macro safe to
        # spell. Clang's -dD emits definitions even when later undefined.
        macros = set()
        if cmd[-1].endswith(".c"):
            preprocessed = subprocess.run(cmd + ["-E", "-dD"], capture_output=True, check=False)
            if preprocessed.returncode:
                return
            macros = set(re.findall(rb"^#define ([a-zA-Z_][a-zA-Z_0-9]*)",
                                    preprocessed.stdout, re.MULTILINE))
        objects = {}
        functions = {}
        records = []
        dump = cmd + ["-fsyntax-only", "-Xclang", "-ast-dump=json"]
        with open(path, "w", encoding="ascii") as output, subprocess.Popen(
                dump, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL) as clang:
            for node in ast_declarations(clang.stdout):
                name = node.get("name", "")
                if not re.fullmatch(r"[a-zA-Z_][a-zA-Z_0-9]*", name):
                    continue
                if node.get("mangledName") != name:
                    continue
                if node["kind"] == "VarDecl" and name.encode() not in macros:
                    ty = node.get("type", {})
                    objects[name] = (node.get("storageClass") == "static" or
                                     objects.get(name, (False, ""))[0],
                                     ty.get("desugaredQualType", ty.get("qualType", "")))
                elif node["kind"] == "FunctionDecl":
                    functions[name] = (node.get("storageClass") == "static" or
                                       functions.get(name, False))
                    pending = list(node.get("inner", []))
                    if not any(n["kind"] == "CompoundStmt" for n in pending):
                        continue
                    has_loop = False
                    hidden = set()
                    while pending:
                        child = pending.pop()
                        if child.get("kind") in ("WhileStmt", "DoStmt", "ForStmt"):
                            has_loop = True
                        if child.get("kind", "").endswith("Decl"):
                            hidden.add(child.get("name"))
                        pending.extend(child.get("inner", []))
                    if not has_loop:
                        continue
                    visible = {obj: dict(local=objects[obj][0], type=objects[obj][1])
                               for obj in sorted(objects.keys() - hidden)}
                    if visible:
                        records.append(dict(unit=os.path.abspath(source), function=name,
                                            function_local=functions[name], objects=visible))
            json.dump(records, output, separators=(",", ":"))
        return clang.returncode == 0
    except (OSError, ValueError, KeyError, RecursionError, MemoryError):
        return False


def declaration_contracts(clang, source, ir):
    """Ask Clang to lower nonnull on address-taken external declarations.

    Clang drops the contract on declarations but retains it on definitions.
    Compile empty definitions separately and accept only exact ABI matches.
    The probe's bodies and other attributes never enter the verified module.
    """
    with open(ir, "rb") as stream:
        text = stream.read()
    taken = set(re.findall(rb"@([\w.$]+)(?![\w.$(])", text))
    declarations = re.compile(rb"^declare .*?@(\w+)\((.*)\)(?= [#!]|$)", re.M)
    targets = {m[1] for m in declarations.finditer(text) if m[1] in taken and b"ptr" in m[2]}
    if not targets:
        return

    syntax = [a for a in clang if a not in ("-c", "-emit-llvm")]
    ast = subprocess.run(syntax + ["-fsyntax-only", "-Xclang", "-ast-print", source],
                         stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    probes = {}
    for line in ast.stdout.splitlines():
        if line.startswith(b" ") or not line.endswith(b";") or b"nonnull" not in line:
            continue
        for name in re.findall(rb"\b(\w+)\(", line):
            if name in targets:
                probes[name] = line[:-1] + b" {}"
    if not probes:
        return

    cmd = clang + ["-include", os.path.abspath(source), "-x", "c", "-", "-o", "-"]
    result = subprocess.run(cmd, input=b"\n".join(probes.values()), stdout=subprocess.PIPE,
                            stderr=subprocess.DEVNULL)
    if result.returncode:
        return
    contracts = {}
    for name, params in re.findall(rb"^define .*?@(\w+)\((.*)\) .*?\{", result.stdout, re.M):
        if name in probes:
            contracts[name] = re.sub(rb" %[\w.$-]+(?=,|$)", b"", params)

    def mark(match):
        params = contracts.get(match[1])
        if not params:
            return match[0]
        # Definitions can add noalias to hidden returns and restrict parameters.
        if b" noalias" not in match[2]:
            params = params.replace(b" noalias", b"")
        if params.replace(b" nonnull", b"") != match[2]:
            return match[0]
        return match[0][:match.start(2) - match.start()] + params.replace(
            b" nonnull", b' "vereda.source.nonnull"') + b")"

    with open(ir, "wb") as stream:
        stream.write(declarations.sub(mark, text))


def compile_and_link(args, flags, inputs, tmp, run):
    """Compiles C with clang and Rust with rustc, and links several modules with
    llvm-link. Returns the IR file to verify, or None on failure."""
    tag = "\033[36m[PROGRESS]\033[0m" if sys.stdout.isatty() else "[PROGRESS]"
    ext = ".ll" if args.keep_ir else ".bc"
    textual = ["-S"] if args.keep_ir else []
    irs = []
    declarations = []
    for index, source in enumerate(inputs):
        if not source.endswith(SOURCE_EXTS):
            irs.append(source)
            continue
        print(tag, "Compiling", source)
        ir = os.path.join(tmp, str(index) + "-" + os.path.basename(source) + ext)
        contracts = False
        if source.endswith(".rs"):
            rustc = [args.rustc, "--edition=2024", "--crate-type=bin", "-C", "panic=abort",
                     "-C", "opt-level=0", "-C", "overflow-checks=on", "-g", source]
            std = rust_std_bitcode(args, run)
            if std:  # the library bodies the program calls, and theirs
                if run(rustc + ["--emit=llvm-bc", "-o", ir + ".bc"]) != 0:
                    return None
                if run([llvm_tool(args.clang, "llvm-link"), "--only-needed"] + textual
                       + [ir + ".bc", std, "-o", ir]) == 0:
                    irs.append(ir)
                    continue
                print("vereda.py: warning: cannot link the Rust standard library bodies; "
                      "calls into the precompiled library stay bodyless", file=sys.stderr)
            cmd = rustc + ["--emit=" + ("llvm-ir" if args.keep_ir else "llvm-bc"), "-o", ir]
        else:
            compiled, mapping = physical_lines(source, tmp)
            clang = clang_command(args, flags, mapping)
            contracts = "-fsanitize=nonnull-attribute" in flags
            if contracts:
                ir = os.path.splitext(ir)[0] + ".ll"
                clang[clang.index("-c")] = "-S"
            cmd = clang + ([] if contracts else textual) + [compiled, "-o", ir]
        if run(cmd) != 0:
            return None
        if contracts:
            declaration_contracts(clang, compiled, ir)
        if args.race_sites and source.endswith((".c", ".i")):
            try:
                write_race_sites(cmd[:-2], source, args.race_sites)
            except (ValueError, OSError, RecursionError) as exc:
                print(f"vereda.py: race witness uses line locations: {exc}", file=sys.stderr)
        if args.witness_names and source.endswith((".c", ".i")):
            evidence = witness_declarations(cmd[:-2], ir + ".decls", source)
            if evidence:
                with open(evidence, encoding="ascii") as stream:
                    declarations.extend(json.load(stream))
        irs.append(ir)
    if declarations:
        args.declarations = os.path.join(tmp, "linked.decls")
        with open(args.declarations, "w", encoding="ascii") as stream:
            json.dump(declarations, stream, separators=(",", ":"))
    if len(irs) == 1:
        return irs[0]
    print(tag, "Linking", len(irs), "modules")
    ir = os.path.join(tmp, "linked" + ext)
    if run([llvm_tool(args.clang, "llvm-link")] + textual + irs + ["-o", ir]) != 0:
        return None
    return ir


def main():
    # No abbreviations: --property, the binary's, is not --property-file.
    parser = argparse.ArgumentParser(add_help=False, description=__doc__, allow_abbrev=False)
    parser.add_argument("-h", "--help", action="store_true")
    parser.add_argument("--bin", help="verifier binary (default: next to this script or build/)")
    parser.add_argument("--invariant-witness", metavar="FILE",
                        help="propose YAML loop invariants to k-induction (one C input, PyYAML)")
    parser.add_argument("--clang", default=os.environ.get("CLANG"),
                        help="clang matching the binary's LLVM (default: $CLANG, CMake's compiler, or clang)")
    parser.add_argument("--rustc", default=os.environ.get("RUSTC"),
                        help="rustc built on LLVM 23 (default: $RUSTC, CMake's compiler, or rustc)")
    parser.add_argument("-m32", action="store_true", help="32-bit target, forwarded to clang")
    parser.add_argument("-m64", action="store_true", help="64-bit target, forwarded to clang")
    parser.add_argument("--std", "-std", help="C language standard, forwarded to clang")
    parser.add_argument("-I", action="append", default=[], help="include directory for clang")
    parser.add_argument("-D", action="append", default=[], help="macro definition for clang")
    parser.add_argument("--keep-ir", action="store_true",
                        help="write the IR handed to the binary next to the input as <input>.ll")
    parser.add_argument("--property-file",
                        help="SV-COMP property file: unreach-call, no-overflow, no-data-race or termination")
    # Parsed below, since argparse takes no --flag=false; listed for -h.
    for flag, check in SANITIZERS.items():
        parser.add_argument(flag, action="store_true",
                            help=f"check with clang's -fsanitize={check}; =false turns it off")
    parser.add_argument("--overflow-check", action="store_true",
                        help="both --ub-signed-overflow-check and --unsigned-overflow-check; "
                        "unlike ESBMC's, no shifts or float-to-integer conversions")
    parser.add_argument("--ub-checks", action="store_true",
                        help="every opt-in undefined-behaviour check: " + ", ".join(UB_CHECKS) +
                        "; it stands for them in its place, so a later one of them "
                        "overrides it, and =false turns them all off")
    parser.add_argument("-v", "--verbose", action="store_true", help="echo every command run")

    # argparse exits with 2, the UNKNOWN code, on a bad option.
    def error(message):
        parser.print_usage(sys.stderr)
        fail(f"{parser.prog}: error: {message}")
    parser.error = error
    # The last flag naming a check decides it; --ub-checks stands for each
    # of UB_CHECKS in its place.
    expanded = []
    for arg in sys.argv[1:]:
        if arg.partition("=")[0] == "--ub-checks":
            value = "true" if boolean(arg) else "false"
            expanded += [f"{flag}={value}" for flag in UB_CHECKS]
        else:
            expanded.append(arg)
    checks, argv = {}, []
    for arg in expanded:
        name = arg.partition("=")[0]
        if name in SANITIZERS or name == "--overflow-check":
            for flag in OVERFLOW if name == "--overflow-check" else (name,):
                checks[flag] = boolean(arg)
        else:
            argv.append(arg)
    args, rest = parser.parse_known_args(argv)
    sanitize = {SANITIZERS[flag] for flag, on in checks.items() if on}
    # Clang's default -ffp-contract=on turns a * b + c into llvm.fmuladd even
    # at -O0, leaving the rounding to the back end: x86-64 without FMA rounds
    # the product and the sum apart, as ESBMC and SV-COMP's verdicts assume,
    # while Vereda and InstCombine's folding fused it. Contraction off gives
    # the fmul and fadd that build runs. An explicit fma() still fuses.
    flags = ["-m32"] * args.m32 + ["-m64"] * args.m64 + ["-ffp-contract=off"]
    if args.std is not None:
        flags.append("-std=" + args.std)
    if args.property_file:
        entry, prop, required = read_property(args.property_file)
        sanitize.update(required)
        rest += ["--entry", entry, "--property", prop]
        # Incremental BMC is the binary's default unless a flag in off is
        # given. Under it, as ESBMC's SV-COMP runs (esbmc-wrapper.py): no
        # largest bound, so the time limit ends the run, and a step of 2. A
        # step of 8 answered more of the tasks that stopped at bound 50 but
        # skipped the small bounds where others fail
        # (docs/survey/2026-11-24-k-step-2.md).
        names = {a.partition("=")[0] for a in rest}
        off = {"--no-incremental-bmc", "--unwind", "--unwindsetname"}
        incremental = "--incremental-bmc" in names or not off & names
        if incremental and not {"--max-k-step", "--unlimited-k-steps"} & names:
            rest += ["--unlimited-k-steps"] + ([] if "--k-step" in names else ["--k-step", "2"])
        # SV-COMP wants a violation witness with a FALSE answer and a
        # correctness witness with a TRUE one. The binary writes a correctness
        # witness for every property, empty but for unreach-call's invariants,
        # and violation witnesses for reach_error and data races.
        if "--witness" not in names:
            if (args.invariant_witness and os.path.exists("witness.yml") and
                    os.path.samefile(args.invariant_witness, "witness.yml")):
                print("vereda.py: skipping default witness output to preserve the input",
                      file=sys.stderr)
            else:
                rest += ["--witness", "witness.yml"]
    if sanitize:
        flags += [f + ",".join(sorted(sanitize)) for f in ("-fsanitize=", "-fsanitize-trap=")]
        # Since clang 22, a trap's location is line 0 of an artificial
        # function inlined at the check, which names the reason; without it,
        # the trap is at the check itself.
        flags.append("-fsanitize-debug-trap-reasons=none")
        # For the binary's list of the run's checks.
        rest.append("--sanitized=" + ",".join(sorted(sanitize)))

    binary = args.bin or find_binary()
    if args.help:
        parser.print_help()
        print("\nBinary options:\n")
        sys.stdout.flush()
        return subprocess.call([binary, "--help"])

    inputs = [a for a in rest if a.endswith(SOURCE_EXTS + IR_EXTS)]
    forwarded = [a for a in rest if a not in inputs]
    if not inputs and "--version" in forwarded:
        return subprocess.call([binary, "--version"])
    if not inputs:
        fail("vereda.py: no input file (.c .i .rs .ll .bc)")
    # A C source that sets the rounding mode is compiled with -frounding-math,
    # so that clang keeps its floating-point operations as constrained
    # intrinsics, which round as fesetround last set (models/fenv.c), instead
    # of folding them to nearest. A plain text scan suffices: a source that
    # only names fesetround loses some folding, nothing else.
    if any(i.endswith((".c", ".i")) and mentions(i, "fesetround") for i in inputs):
        flags.append("-frounding-math")
    if any(i.endswith(".rs") for i in inputs):
        if args.std is not None:
            fail("vereda.py: --std selects a C language standard and does not apply to Rust")
        if args.m32:
            fail("vereda.py: Rust source currently supports the host 64-bit target only")
        if checks or args.property_file or args.I or args.D:
            fail("vereda.py: Rust source does not support C sanitizer, property-file, -I or -D flags")
        args.rustc = args.rustc or find_rustc(binary)
        version = subprocess.run([args.rustc, "-vV"], capture_output=True, text=True,
                                 check=False)
        if version.returncode or not re.search(r"^LLVM version: 23\.", version.stdout, re.M):
            fail("vereda.py: Rust input needs a rustc built on LLVM 23; "
                 "pass --rustc or reconfigure CMake")
        args.rustc_version = version.stdout
    if args.std is not None and not any(i.endswith((".c", ".i")) for i in inputs):
        fail("vereda.py: --std needs C inputs, not .ll or .bc")
    if any(f.startswith("-fsanitize=") for f in flags) and any(i.endswith(IR_EXTS) for i in inputs):
        fail("vereda.py: clang compiles the overflow checks in, so they need C inputs, "
             "not .ll or .bc")
    # The traps are already compiled into IR: the binary leaves out the
    # kinds turned off.
    if any(i.endswith(IR_EXTS) for i in inputs):
        forwarded += [f"{flag}={'true' if on else 'false'}" for flag, on in checks.items()]

    # Clang can fold a literal zero division before emitting IR. The binary
    # validates property names; inspect its selection here only for instrumentation.
    selection = argparse.ArgumentParser(add_help=False, allow_abbrev=False)
    selection.add_argument("--property", default="all")
    selection.error = error
    selected, _ = selection.parse_known_args(forwarded)
    div_by_zero = True
    count_zero = False
    float_cast_overflow = False
    alignment = False
    pointer_check = True
    vla_size = True
    multi_property = False
    for flag in forwarded:
        name = flag.partition("=")[0]
        if name == "--ub-div-by-zero-check":
            div_by_zero = boolean(flag)
        if name == "--ub-count-zero-check":
            count_zero = boolean(flag)
        if name == "--ub-float-cast-overflow-check":
            float_cast_overflow = boolean(flag)
        if name == "--ub-pointer-check":
            pointer_check = boolean(flag)
        if name == "--vla-size-check":
            vla_size = boolean(flag)
        if name == "--ub-alignment-check":
            alignment = boolean(flag)
        if name == "--multi-property":
            multi_property = boolean(flag)
    if any(i.endswith((".c", ".i")) for i in inputs) and selected.property == "all":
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
            # A memcpy the user calls stays a library call, so the binary
            # checks only the intrinsic ones, clang's struct copies.
            flags += ["-fno-builtin-memcpy", "-fno-builtin-memmove"]
        if div_by_zero:
            # The nonreturning handler retains the operands, unlike ubsantrap's
            # shared code for zero division and signed division overflow.
            flags += ["-fsanitize=integer-divide-by-zero",
                      "-fno-sanitize-recover=integer-divide-by-zero",
                      "-fsanitize-debug-trap-reasons=none"]

    if (any(i.endswith((".c", ".i")) for i in inputs) and pointer_check
            and selected.property in ("all", "valid-memsafety")):
        # Recoverable checks keep both paths: filtering pointer properties must
        # not turn the nonnull contract into an assumption.
        flags += ["-fsanitize=nonnull-attribute", "-fsanitize-recover=nonnull-attribute"]
        # Clang checks the original subscript before folding a constant
        # global address. The loader strips the redundant dynamic guards.
        flags += ["-fsanitize=array-bounds", "-fsanitize-trap=array-bounds",
                  "-fsanitize-debug-trap-reasons=none"]

    os.environ.pop("VEREDA_WITNESS_DECLS", None)
    args.declarations = None
    names = {a.partition("=")[0] for a in forwarded}
    args.witness_names = (selected.property == "unreach-call" and "--witness" in names
                          and bool({"--k-induction", "--k-induction-parallel"} & names))

    def run(cmd):
        if args.verbose:
            print("+", " ".join(cmd), file=sys.stderr)
        sys.stdout.flush()
        if args.declarations:
            return subprocess.call(cmd, env=dict(os.environ, VEREDA_WITNESS_DECLS=args.declarations))
        return subprocess.call(cmd)

    version = subprocess.run([binary, "--version"], capture_output=True, text=True, check=False)
    print(version.stdout, end="", flush=True)
    if version.stderr:
        print(version.stderr, end="", file=sys.stderr)
    if version.returncode != 0:
        return ERROR_EXIT
    args.clang = args.clang or find_clang(binary)
    if any(i.endswith((".c", ".i")) for i in inputs):
        check_clang(args.clang, version.stdout)
    remove_stale_temporaries()
    with tempfile.TemporaryDirectory(prefix=f"vereda-py-{os.getpid()}-") as tmp:
        lock = open(os.path.join(tmp, LOCK), "wb")  # pylint: disable=consider-using-with
        fcntl.flock(lock, fcntl.LOCK_EX)
        if multi_property and any(i.endswith((".c", ".i")) for i in inputs):
            assert_dir = os.path.join(tmp, "_vereda_assert")
            os.makedirs(assert_dir)
            with open(os.path.join(assert_dir, "assert.h"), "w",
                      encoding="utf-8") as f:
                f.write(ASSERT_HEADER)
            flags += ["-isystem", assert_dir]
        args.bin = binary
        args.race_sites = None
        os.environ.pop("VEREDA_RACE_SITES", None)
        if "--witness" in names and (selected.property == "no-data-race" or
                                     "--ub-data-race-check" in names):
            args.race_sites = os.path.join(tmp, "race-sites")
            os.environ["VEREDA_RACE_SITES"] = args.race_sites
        ir = compile_and_link(args, flags, inputs, tmp, run)
        if ir is None:
            return ERROR_EXIT
        if args.invariant_witness:
            if len(inputs) != 1 or not inputs[0].endswith((".c", ".i")):
                fail("vereda.py: --invariant-witness requires one C input")
            if not any(boolean(flag) for flag in forwarded if flag.partition("=")[0] in
                       ("--k-induction", "--k-induction-parallel")):
                print("vereda.py: warning: --invariant-witness ignored without --k-induction",
                      file=sys.stderr)
            else:
                try:
                    markers = list(compile_markers(args, flags, inputs[0], tmp, run))
                except ValueError as error:
                    fail(f"vereda.py: cannot read loop locations: {error}")
                if not markers:
                    print("vereda.py: no witness markers compiled", file=sys.stderr)
                forwarded.extend(markers)
        if args.keep_ir:
            shutil.copy(ir, inputs[0] + ".ll")
        return run([binary, "--no-banner"] + forwarded + [ir])


if __name__ == "__main__":
    signal.signal(signal.SIGTERM, stop)
    signal.signal(signal.SIGHUP, stop)
    try:
        try:
            code = main()
        except Stopped as e:
            code = -e.args[0]
        # A binary a signal stopped (a crash) stops this the same way, so that
        # BenchExec and the shell report the signal, not an exit code.
        if code is not None and code < 0:
            signal.signal(-code, signal.SIG_DFL)
            os.kill(os.getpid(), -code)
        sys.exit(code)
    except OSError as e:
        # A clang, llvm-link or binary that cannot be run, or an input that
        # cannot be read: an error, not the traceback's exit code 1 (FAILED).
        fail(f"vereda.py: {e}")
