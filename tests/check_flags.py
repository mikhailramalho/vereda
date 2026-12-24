#!/usr/bin/env python3
"""Check defaults, independent opt-outs, and unsupported check diagnostics."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

frontend, binary, clang = sys.argv[1:]
command = [sys.executable, frontend, "--bin", binary, "--clang", clang]


def check(command, status, message):
    if "--property-file" in command:
        command = list(command)
        command[1] = str(Path(command[1]).with_name("vereda-wrapper.py"))
    result = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            text=True, check=False, timeout=30)
    assert result.returncode == status, result.stdout
    assert message in result.stdout, result.stdout
    return result.stdout


with tempfile.TemporaryDirectory() as directory:
    tmp = Path(directory)
    source = tmp / "main.c"
    ir = tmp / "main.ll"
    ir.write_text("define i32 @main() { ret i32 0 }\n")
    for prefix in ([binary], command):
        check(prefix + [str(ir), "--ub-data-race-check"], 0, "VERIFICATION SUCCESSFUL")
        check(prefix + [str(ir), "--deadlock-check"], 0, "VERIFICATION SUCCESSFUL")
        for flags in (["--memory-leak-check"],
                      ["--memory-leak-check", "--no-reachable-memory-leak"]):
            check(prefix + [str(ir)] + flags, 0, "VERIFICATION SUCCESSFUL")
        check(prefix + [str(ir), "--no-reachable-memory-leak"], 6,
              "requires --memory-leak-check")
        check(prefix + [str(ir), "--memory-leak-check", "--property=valid-memcleanup"],
              6, "require --property all")

    source.write_text("#include <assert.h>\nint main(void) { assert(0); }\n")
    check(command + [str(source)], 1, "__assert_fail")
    check(command + [str(source), "--no-assertions"], 0, "VERIFICATION SUCCESSFUL")
    source.write_text("extern void __VERIFIER_assert(int);\n"
                      "int main(void) { __VERIFIER_assert(0); }\n")
    check(command + [str(source), "--no-assertions"], 0, "VERIFICATION SUCCESSFUL")

    # VLA dimensions share the default-on size check with oversized alloca.
    # Disabling it must work on both C input and existing sanitizer IR.
    vla = Path(frontend).resolve().parent / "tests/vereda/vla_nonpositive.c"
    source.write_text(vla.read_text())
    check(command + [str(source), "--unwind=1", "--keep-ir"],
          1, "VLA array dimension must be greater than zero")
    kept_vla = Path(str(source) + ".ll")
    for prefix, input_file in ((command, source), ([binary], kept_vla)):
        check(prefix + [str(input_file), "--unwind=1", "--vla-size-check=false"],
              0, "VERIFICATION SUCCESSFUL")
        check(prefix + [str(input_file), "--unwind=1", "--no-assertions"],
              1, "VLA array dimension must be greater than zero")
        check(prefix + [str(input_file), "--unwind=1", "--property=no-overflow"],
              0, "VERIFICATION SUCCESSFUL")

    # Disabling assertions keeps pointer checks, and vice versa.
    source.write_text('int main(void) { volatile char *p = "x"; *p = 1; }\n')
    check(command + [str(source), "--no-assertions"], 1, "write access to string constant")
    check(command + [str(source), "--ub-pointer-check=false"], 0, "VERIFICATION SUCCESSFUL")

    # The [INFO] Checks line names the checks the run counts, and only those:
    # a property counts its own and the unwinding assertions.
    source.write_text("int main(void) { return 0; }\n")
    overflow = tmp / "overflow.prp"
    overflow.write_text("CHECK( init(main()), LTL(G ! overflow) )\n")
    defaults = "assertions, unwinding-assertions, pointer, pointer-relation, div-by-zero, vla-size"
    for flags, families in (
            ([], defaults),
            (["--no-assertions", "--ub-pointer-check=false", "--vla-size-check=false"],
             "unwinding-assertions, div-by-zero"),
            (["--ub-pointer-relation-check=false"],
             "assertions, unwinding-assertions, pointer, div-by-zero, vla-size"),
            (["--ub-shift-check", "--overflow-check", "--ub-uninit-check", "--ub-alignment-check"],
             defaults + ", shift, signed-overflow, unsigned-overflow, alignment, uninit"),
            (["--ub-float-cast-overflow-check", "--ub-count-zero-check"],
             defaults + ", float-cast-overflow, count-zero"),
            (["--property", "unreach-call", "--ub-shift-check"], "reach-error, unwinding-assertions"),
            (["--property", "valid-free"], "unwinding-assertions, valid-free"),
            (["--property-file", str(overflow)], "unwinding-assertions, shift, signed-overflow"),
            (["--property", "no-overflow"], "unwinding-assertions, shift, signed-overflow"),
            (["--property=no-overflow", "--ub-signed-overflow-check=false"],
             "unwinding-assertions"),
            (["--property=no-overflow", "--overflow-check"],
             "unwinding-assertions, signed-overflow, unsigned-overflow"),
            (["--property", "termination"], "unwinding-assertions"),
            # An error label counts where the walker counts it.
            (["--error-label", "ERROR"],
             "assertions, error-label ERROR, unwinding-assertions, pointer, pointer-relation, "
             "div-by-zero, vla-size"),
            (["--error-label", "ERROR", "--property", "unreach-call"],
             "reach-error, error-label ERROR, unwinding-assertions"),
            (["--error-label", "ERROR", "--no-assertions"],
             "unwinding-assertions, pointer, pointer-relation, div-by-zero, vla-size"),
            (["--error-label", "ERROR", "--property", "termination"], "unwinding-assertions")):
        check(command + [str(source)] + flags, 0, "[INFO] Checks: " + families + "\n")
    ir.write_text("define i32 @main() { ret i32 0 }\n")
    check([binary, str(ir), "--no-assertions", "--no-unwinding-assertions",
           "--ub-pointer-check=false", "--ub-div-by-zero-check=false", "--vla-size-check=false"],
          0, "[INFO] Checks: none\n")
    source.write_text("#include <assert.h>\nint main(void) { assert(0); }\n")
    check(command + [str(source), "--ub-pointer-check=false"], 1, "__assert_fail")

    # Direct C property selection must request instrumentation from clang.
    # The wrapper appends its own explicit checks after any caller overrides.
    source.write_text("extern int __VERIFIER_nondet_int(void);\n"
                      "int main(void) { int x = __VERIFIER_nondet_int(); "
                      "int y = x + 1; return y != 0; }\n")
    shift_input = tmp / "shift.i"
    shift_input.write_text("extern int __VERIFIER_nondet_int(void);\n"
                           "int main(void) { return 1 << __VERIFIER_nondet_int(); }\n")
    for arch in ("-m32", "-m64"):
        add_cmd = command + [arch, str(source), "--property", "no-overflow"]
        shift_cmd = command + [arch, str(shift_input), "--property=no-overflow"]
        check(add_cmd, 1, "FALSE_OVERFLOW")
        check(shift_cmd, 1, "FALSE_OVERFLOW")
        check(add_cmd + ["--ub-shift-check"], 0, "VERIFICATION SUCCESSFUL")
        check(shift_cmd + ["--ub-signed-overflow-check"], 0, "VERIFICATION SUCCESSFUL")
        check(command + [arch, str(source), "--property-file", str(overflow),
                         "--ub-signed-overflow-check=false"], 1, "FALSE_OVERFLOW")
    check(command + [str(ir), "--property=no-overflow"], 0, "VERIFICATION SUCCESSFUL")
    source.write_text("extern unsigned __VERIFIER_nondet_uint(void);\n"
                      "int main(void) { return __VERIFIER_nondet_uint() + 1u; }\n")
    unsigned_cmd = command + [str(source), "--property=no-overflow"]
    check(unsigned_cmd, 0, "VERIFICATION SUCCESSFUL")
    check(unsigned_cmd + ["--unsigned-overflow-check"], 1, "FALSE_OVERFLOW")

    # Run directly on IR whose sanitizer traps clang compiled in, without
    # vereda's --sanitized, the binary lists them too; with it, both.
    kept = tmp / "main.c.ll"
    source.write_text("int main(int argc, char **argv) { return (argc << argc) + argc; }\n")
    check(command + [str(source), "--ub-shift-check", "--ub-signed-overflow-check", "--keep-ir"],
          1, "VERIFICATION FAILED")
    check([binary, str(kept)], 1, "[INFO] Checks: " + defaults + ", shift, signed-overflow\n")
    check([binary, str(kept), "--sanitized=unsigned-integer-overflow"], 1,
          "[INFO] Checks: " + defaults + ", shift, signed-overflow, unsigned-overflow\n")
    check([binary, str(kept), "--property", "unreach-call"], 0,
          "[INFO] Checks: reach-error, unwinding-assertions\n")
    source.write_text("int main(int argc, char **argv) { return (unsigned)argc * 3u; }\n")
    check(command + [str(source), "--unsigned-overflow-check", "--keep-ir"], 1, "VERIFICATION FAILED")
    check([binary, str(kept)], 1, "[INFO] Checks: " + defaults + ", unsigned-overflow\n")
    # With optimisation, clang shares one trap block between a function's
    # checks, signed and unsigned alike: each branch into it counts.
    for program, families in (
            ("g = argc + 7; return argc + 9;", "signed-overflow"),
            ("g = argc + 7; u = (unsigned)argc + 3u; return argc + 9;",
             "signed-overflow, unsigned-overflow")):
        source.write_text("int g;\nunsigned u;\nint main(int argc, char **argv) { "
                          + program + " }\n")
        sanitizers = "-fsanitize=signed-integer-overflow,unsigned-integer-overflow"
        subprocess.run([clang, "-S", "-emit-llvm", "-O2", sanitizers,
                        sanitizers.replace("-fsanitize=", "-fsanitize-trap="),
                        str(source), "-o", str(ir)], check=True)
        assert re.search(r"preds = %\w+, %\w+\n.*@llvm\.ubsantrap", ir.read_text()), "no shared trap"
        check([binary, str(ir)], 1, "[INFO] Checks: " + defaults + ", " + families + "\n")
    # On IR the binary leaves out the traps of a kind whose flag is =false,
    # the later of its own flag and --overflow-check deciding, and checks
    # every trap without a flag. vereda forwards the flags on IR input,
    # where it refuses to turn a check on, as it cannot compile it in.
    # Two paths: a shift out of range and an add that overflows.
    traps = tmp / "traps.c"
    traps.write_text("int main(int argc, char **argv) {\n  if (argc > 100)\n"
                     "    return argc << argc;\n  return argc + 2147483600;\n}\n")
    check(command + [str(traps), "--ub-shift-check", "--overflow-check", "--keep-ir"], 1,
          "VERIFICATION FAILED")
    kept_traps = tmp / "traps.c.ll"
    shift, add = "undefined behavior on shift operation", "arithmetic overflow on add"
    for flags, status, families, reported in (
            ([], 1, ", shift, signed-overflow", (shift, add)),
            (["--ub-shift-check=false"], 1, ", signed-overflow", (add,)),
            (["--ub-signed-overflow-check=false"], 1, ", shift", (shift,)),
            (["--overflow-check=false"], 1, ", shift", (shift,)),
            (["--unsigned-overflow-check=false"], 1, ", shift, signed-overflow", (shift, add)),
            (["--ub-shift-check=false", "--overflow-check=false"], 0, "", ()),
            (["--ub-shift-check=false", "--overflow-check=false", "--ub-signed-overflow-check"],
             1, ", signed-overflow", (add,)),
            (["--ub-shift-check=false", "--ub-signed-overflow-check", "--overflow-check=false"],
             0, "", ()),
            (["--ub-shift-check=false", "--ub-shift-check", "--overflow-check=false"],
             1, ", shift", (shift,))):
        frontend = all(f.endswith("=false") for f in flags)
        for prefix in [[binary]] + [command] * frontend:
            output = check(prefix + [str(kept_traps), "--multi-property"] + flags, status,
                           "[INFO] Checks: " + defaults + families + "\n")
            for comment in (shift, add):
                assert (comment in output) == (comment in reported), output
    check(command + [str(kept_traps), "--ub-shift-check"], 6, "need C inputs")
    # C input: vereda compiles in only the checks turned on, as before.
    output = check(command + [str(traps), "--overflow-check", "--ub-shift-check=false",
                              "--multi-property"], 1,
                   "[INFO] Checks: " + defaults + ", signed-overflow, unsigned-overflow\n")
    assert shift not in output and add in output, output
    # A trap that clang -O2 shares between a signed and an unsigned check
    # keeps the branches of the kind still on.
    # argc is not negative: the unsigned add overflows for argc >= 3.
    source.write_text("int g;\nunsigned u;\nint main(int argc, char **argv) {"
                      " g = argc + 7; u = (unsigned)argc + 0xfffffffdu; return argc + 9; }\n")
    both = "-fsanitize=signed-integer-overflow,unsigned-integer-overflow"
    subprocess.run([clang, "-S", "-emit-llvm", "-O2", both,
                    both.replace("-fsanitize=", "-fsanitize-trap="), str(source), "-o", str(ir)],
                   check=True)
    for flags, status, families in (
            (["--unsigned-overflow-check=false"], 1, ", signed-overflow"),
            (["--ub-signed-overflow-check=false"], 1, ", unsigned-overflow"),
            (["--overflow-check=false"], 0, "")):
        check([binary, str(ir)] + flags, status, "[INFO] Checks: " + defaults + families + "\n")
    # A division trap checks a divisor of zero or INT_MIN / -1, by what its
    # branch compares; div-by-zero, also the binary's own check, is listed once,
    # and --ub-div-by-zero-check=false leaves its trap out (#446).
    # argc is at least 1: argc - 1 may be zero.
    source.write_text("int main(int argc, char **argv) { return 100 / (argc - 1); }\n")
    unflagged = "assertions, unwinding-assertions, pointer, pointer-relation, vla-size, "
    for sanitizer, status, flags, families in (
            ("integer-divide-by-zero", 1, [], defaults),
            ("integer-divide-by-zero", 0, ["--ub-div-by-zero-check=false"],
             unflagged.rstrip(", ")),
            ("signed-integer-overflow", 0, ["--ub-div-by-zero-check=false"],
             unflagged + "signed-overflow")):
        subprocess.run([clang, "-S", "-emit-llvm", "-fsanitize=" + sanitizer,
                        "-fsanitize-trap=" + sanitizer, str(source), "-o", str(ir)], check=True)
        check([binary, str(ir)] + flags, status, "[INFO] Checks: " + families + "\n")
    # This unused load/division result is removed by IR preparation without a check.
    # n, main's argc, is at least 1 (as ESBMC assumes): n - 1 may be zero.
    source.write_text("int main(int n, char **argv) { int unused = 7 / (n - 1); return 0; }\n")
    for flags in ([], ["-m32"], ["--no-assertions"], ["--incremental-solver"], ["--incremental-bmc"]):
        check(command + [str(source)] + flags, 1, "division by zero")
    check(command + [str(source), "--ub-div-by-zero-check=false"], 0, "VERIFICATION SUCCESSFUL")

    # Safe compiler checks leave neither a handler nor diagnostic address constraints.
    source.write_text("extern void __VERIFIER_assert(int);\n"
                      "int main(int n, char **argv) { int d = 1; __VERIFIER_assert(n / d == n); }\n")
    prepared = check(command + [str(source), "--dump-ir-only"], 0, "define")
    assert "__ubsan_handle_divrem_overflow_abort" not in prepared, prepared
    assert "@.src" not in prepared, prepared
    output = check(command + [str(source), "--dump-smt-only"], 0, "set-logic")
    assert "base#" not in output, output

    source.write_text("int main(int n, char **argv) { int unused = 7 / (n - 1); return 0; }\n")
    check(command + [str(source), "--ub-div-by-zero-check=true"], 1, "division by zero")
    for flags, status in ((["--ub-div-by-zero-check=false", "--ub-div-by-zero-check"], 1),
                          (["--ub-div-by-zero-check", "--ub-div-by-zero-check=false"], 0)):
        check(command + [str(source)] + flags, status, "VERIFICATION")
        source_ir = tmp / "order.ll"
        source_ir.write_text("define i32 @main(i32 %n) {\n %unused = sdiv i32 7, %n\n ret i32 0\n}\n")
        check([binary, str(source_ir)] + flags, status, "VERIFICATION")
    output = check(command + [str(source)], 1, "[main.division-by-zero.1]")
    assert "main.assertion." not in output and "division-by-zero.2" not in output, output
    assert "Properties: 1 checked" in output, output
    prepared = check(command + [str(source), "--dump-ir-only"], 0,
                     "__ubsan_handle_divrem_overflow_abort")
    assert "__vereda_check_divisor" not in prepared, prepared
    for integer, flags in (("long long", []), ("long long", ["-m32"]), ("__int128", []),
                           ("_BitInt(12)", []), ("_BitInt(129)", [])):
        source.write_text(f"int main(int n, char **p) {{ {integer} d = n - 1; return (int)(7 / d); }}\n")
        output = check(command + [str(source)] + flags, 1, "[main.division-by-zero.1]")
        assert "arithmetic-overflow." not in output, output
    source.write_text("int main(void) { int unused = 1 / 0; return 0; }\n")
    output = check(command + [str(source)], 1, "[main.division-by-zero.1]")
    assert "main.assertion." not in output, output
    check(command + [str(source), "--ub-div-by-zero-check=false"], 0, "VERIFICATION SUCCESSFUL")

    for operation in ("sdiv", "udiv", "srem", "urem"):
        ir.write_text(f"define i32 @main(i32 %n) {{\n %unused = {operation} i32 7, %n\n ret i32 0\n}}\n")
        check([binary, str(ir)], 1, "division by zero")
        check([binary, str(ir), "--ub-div-by-zero-check=false"], 0, "VERIFICATION SUCCESSFUL")
    ir.write_text("define i32 @main() {\n"
                  " %unused = udiv <2 x i32> <i32 4, i32 8>, <i32 2, i32 0>\n ret i32 0\n}\n")
    check([binary, str(ir)], 1, "division by zero")

    ir.write_text("declare void @__VERIFIER_assert(i32)\n"
                  "define i32 @main() {\n call void @__VERIFIER_assert(i32 0)\n"
                  " %unused = sdiv i32 7, 0\n ret i32 0\n}\n")
    output = check([binary, str(ir), "--multi-property"], 1, "division by zero")
    assert "__VERIFIER_assert" in output, output
    # Cleaning a dead handler must preserve the other side of a symbolic branch.
    ir.write_text("declare void @__VERIFIER_error() noreturn\n"
                  "declare void @__ubsan_handle_divrem_overflow_abort(ptr, i64, i64) noreturn\n"
                  "define i32 @main(i1 %which) {\n"
                  " br i1 %which, label %bad, label %safe\n"
                  "bad:\n call void @__VERIFIER_error()\n unreachable\n"
                  "safe:\n br i1 true, label %done, label %dead\n"
                  "dead:\n call void @__ubsan_handle_divrem_overflow_abort(ptr null, i64 7, i64 1)\n"
                  " unreachable\ndone:\n ret i32 0\n}\n")
    check([binary, str(ir)], 1, "__VERIFIER_error")
    ir.write_text('@type = constant {i16, i16, [4 x i8]} {i16 0, i16 13, [4 x i8] c"i64\\00"}\n'
                  '@data = constant {{ptr, i32, i32}, ptr} {{ptr, i32, i32} zeroinitializer, ptr @type}\n'
                  "declare void @__ubsan_handle_divrem_overflow_abort(ptr, i64, i64) noreturn\n"
                  "define i32 @main(i64 %n) {\n"
                  " call void @__ubsan_handle_divrem_overflow_abort(ptr @data, i64 0, i64 %n)\n"
                  " unreachable\n}\n")
    output = check([binary, str(ir), "--multi-property"], 1, "[main.division-by-zero.1]")
    assert "[main.arithmetic-overflow.1]" in output, output

    source.write_text("#include <assert.h>\nint main(void) {\n"
                      " assert(0); volatile int n = 0; return 7 / n; }\n")
    # Preserve the preceding assertion even though continuation ends at zero division.
    check(command + [str(source)], 1, "__assert_fail")
    source.write_text("extern void __VERIFIER_assert(int);\nint main(void) {\n"
                      " __VERIFIER_assert(0); volatile int n = 0; return 7 / n; }\n")
    output = check(command + [str(source), "--multi-property"], 1, "division by zero")
    assert "__VERIFIER_assert" in output, output

    source.write_text("#include <limits.h>\nint main(int n, char **argv) {\n"
                      " if (n == INT_MAX) return n + 1; return 0; }\n")
    check(command + [str(source)], 0, "VERIFICATION SUCCESSFUL")
    check(command + [str(source), "--ub-signed-overflow-check", "--no-assertions"],
          1, "arithmetic overflow on add")
    check(command + [str(source), "--unsigned-overflow-check"], 0, "VERIFICATION SUCCESSFUL")
    check(command + [str(source), "--overflow-check"], 1, "arithmetic overflow on add")
    check(command + [str(source), "--overflow-check", "--ub-signed-overflow-check=false"],
          0, "VERIFICATION SUCCESSFUL")
    check(command + [str(source), "--ub-signed-overflow-check=maybe"], 6, "takes true or false")
    source.write_text("#include <limits.h>\n"
                      "int main(void) { return INT_MIN / -1; }\n")
    output = check(command + [str(source), "--overflow-check"], 1, "VERIFICATION FAILED")
    assert "division-by-zero." not in output, output
    source.write_text("#include <limits.h>\nint main(int n, char **argv) {\n"
                      " if (n == 1) return 7 / (n - 1); return INT_MIN / -1; }\n")
    output = check(command + [str(source), "--overflow-check", "--multi-property"],
                   1, "[main.division-by-zero.1]")
    assert "division-by-zero.2" not in output, output
    # n, main's argc, is not negative: the add overflows for n >= 1.
    source.write_text("int main(int n, char **argv) { return (unsigned)n + 0xffffffffu; }\n")
    check(command + [str(source)], 0, "VERIFICATION SUCCESSFUL")
    check(command + [str(source), "--unsigned-overflow-check"], 1, "arithmetic overflow on add")
    check(command + [str(source), "--overflow-check"], 1, "arithmetic overflow on add")
    check(command + [str(source), "--ub-signed-overflow-check"], 0, "VERIFICATION SUCCESSFUL")
    source.write_text("int main(int n, char **argv) { return 1 << n; }\n")
    check(command + [str(source)], 0, "VERIFICATION SUCCESSFUL")
    check(command + [str(source), "--ub-shift-check"], 1, "undefined behavior on shift operation shl")
    check(command + [str(source), "--ub-shift-check=false"], 0, "VERIFICATION SUCCESSFUL")
    check(command + [str(source), "--overflow-check"], 0, "VERIFICATION SUCCESSFUL")

    # --ub-checks finds one violation of each opt-in family, and stands for
    # the flags in its place: the last flag naming a check decides it.
    source.write_text("extern int __VERIFIER_nondet_int(void);\n"
                      "extern double __VERIFIER_nondet_double(void);\n"
                      "int main(void) {\n"
                      "  int n = __VERIFIER_nondet_int(), r = 0;\n"
                      "  r += n + 1;\n"
                      "  r += 1 << n;\n"
                      "  r += (int)__VERIFIER_nondet_double();\n"
                      "  r += __builtin_ctz(n);\n"
                      "  long b[2] = {0, 0};\n"
                      "  r += *(int *)((char *)b + (unsigned)n % 4);\n"
                      "  int u;\n"
                      "  r += u;\n"
                      "  return r;\n"
                      "}\n")
    families = {"--ub-signed-overflow-check": "arithmetic overflow on add",
                "--ub-shift-check": "undefined behavior on shift operation",
                "--ub-float-cast-overflow-check": "floating-point conversion out of range",
                "--ub-count-zero-check": "__builtin_clz/ctz of zero is undefined",
                "--ub-alignment-check": "Incorrect alignment when accessing data object",
                "--ub-uninit-check": "use of uninitialized variable: u"}
    run = command + [str(source), "--multi-property"]
    check(run, 0, "VERIFICATION SUCCESSFUL")
    output = check(run + ["--ub-checks"], 1, "VERIFICATION FAILED")
    assert all(text in output for text in families.values()), output
    for flag, text in families.items():
        output = check(run + ["--ub-checks", flag + "=false"], 1, "VERIFICATION FAILED")
        assert text not in output, output
        assert all(t in output for f, t in families.items() if f != flag), output
        check(run + [flag + "=false", "--ub-checks"], 1, text)
    check(run + ["--ub-shift-check", "--ub-checks=false"], 0, "VERIFICATION SUCCESSFUL")
    check(run + ["--ub-checks=maybe"], 6, "--ub-checks takes true or false")
    # Unsigned overflow is defined, so --ub-checks leaves it out.
    source.write_text("int main(int n, char **p) { unsigned u = n; return u + 4294967295u > 0; }\n")
    check(command + [str(source), "--ub-checks"], 0, "VERIFICATION SUCCESSFUL")
    check(command + [str(source), "--unsigned-overflow-check"], 1, "VERIFICATION FAILED")

    source.write_text("extern void reach_error(void);\n"
                      "int main(int n, char **argv) { int x = 7 / (n - 1); reach_error(); return x; }\n")
    prop = tmp / "unreach.prp"
    prop.write_text("CHECK( init(main()), LTL(G ! call(reach_error())) )\n")
    check(command + [str(source), "--property-file", str(prop)], 1, "FALSE_REACH")
    check(command + [str(source), "--property-file", str(prop), "--no-assertions"], 6, "conflicts")
    ir.write_text("define i32 @main() { ret i32 0 }\n")
    check([binary, str(ir), "--property=unreach-call", "--no-assertions"], 6, "conflicts")
    check([binary, str(ir), "--property=valid-free", "--ub-pointer-check=false"], 6, "conflicts")
    check([binary, str(ir), "--property=termination", "--no-unwinding-assertions"], 6, "conflicts")

    # A divisor that becomes constant after mem2reg must not block summaries.
    source.write_text("unsigned a[1024];\nint main(void) { unsigned d = 2;\n"
                      " for (unsigned i = 0; i < 1024; ++i) a[i] = i / d; return 0; }\n")
    for property_name in ("unreach-call", "no-overflow"):
        flags = ["--property", property_name, "--no-scalar-reachability"]
        # No-overflow has no check left here, so it answers without a walk (#870).
        output = check(command + [str(source)] + flags, 0,
                       "Summarised 1 array loop(s)" if property_name == "unreach-call"
                       else "No overflow check is left")
        assert "VERIFICATION SUCCESSFUL" in output, output
        prepared = check(command + [str(source), "--dump-ir-only"] + flags, 0, "define")
        assert "__vereda_check_divisor" not in prepared, prepared

    # Null checks go in only where they count: not under unreach-call or no-overflow.
    source.write_text("static int get(int *p) { return *p; }\nint main(void) { return get(0); }\n")
    for property_name in ("unreach-call", "no-overflow"):
        prepared = check(command + [str(source), "--dump-ir-only", "--property", property_name], 0,
                         "define")
        assert "__vereda_check_deref" not in prepared, prepared
    prepared = check(command + [str(source), "--dump-ir-only"], 0, "define")
    assert "__vereda_check_deref" in prepared, prepared

    # User assertion selection must not disable completeness checks.
    source.write_text("int main(int n, char **argv) { while (n > 0) { --n; } }\n")
    check(command + [str(source), "--no-assertions", "--unwind", "1", "--no-summarize-array-loops"],
          1, "unwinding assertion")
