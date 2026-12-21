"""Build a diagnostic binary beside vereda without changing the source checkout."""
from pathlib import Path
import re
import shlex
import subprocess
import sys


root = Path(sys.argv[1]).resolve()
build = root / "build"
commands = subprocess.check_output(["ninja", "-C", build, "-t", "commands", "vereda"],
                                   text=True).splitlines()


def compile_variant(stem, name, contents):
    source = str(root / "src" / (stem + ".cpp"))
    line = next(c for c in commands if c.endswith(" -c " + source))
    args = shlex.split(line)
    obj = args[args.index("-o") + 1]
    filename = name + ".cpp"
    (build / filename).write_text(contents)
    args = [a.replace(obj, name + ".o").replace(source, filename) for a in args]
    subprocess.run(args, cwd=build, check=True)


def link(name, extra):
    command = commands[-1].replace(" -o vereda ", " -o " + name + " ")
    assert command != commands[-1] and " libvereda.a " in command
    command = command.replace(" libvereda.a ", " " + extra + " libvereda.a ")
    command = command.replace("link.d", name + ".d")
    subprocess.run(command, cwd=build, shell=True, check=True)


walker = (root / "src/walker/walker.cpp").read_text()
# Time evaluation of the query operands together with the call. Each
# diagnostic names its line in the original file. Leave the solver's
# return value and all caller decisions unchanged.
for match in reversed(list(re.finditer(r"\bs\.checkSatAssuming\(", walker))):
    start, end = match.span()
    depth = 1
    while depth:
        depth += (walker[end] == "(") - (walker[end] == ")")
        end += 1
    line = walker.count("\n", 0, start) + 1
    replacement = """([&] {
        auto beginProbe = std::chrono::steady_clock::now();
        auto response = %s;
        std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - beginProbe;
        fprintf(stderr, "QUERY %%d %%.6f\\n", %d, elapsed.count());
        return response;
      }())""" % (walker[start:end], line)
    walker = walker[:start] + replacement + walker[end:]
if "--range" in sys.argv:
    # This build measures the first nontrivial range query only. It
    # never returns a verification verdict.
    walker = walker.replace(
        "bound = rangeBound(extent, guard, {dst});",
        'llvm::errs() << "MEMORY " << name << " " << ir::location(c).display() << "\\n";\n'
        "        bound = rangeBound(extent, guard, {dst});")
    start = walker.index("std::optional<uint64_t> rangeBound(")
    cut = walker.index("return response;", start)
    walker = walker[:cut] + ('fprintf(stderr, "BOUND %llu UNSAT %d\\n", '
                             'static_cast<unsigned long long>(bound), '
                             'response == camada::CheckResult::UNSAT); '
                             'std::fflush(stderr); std::_Exit(0); ') + walker[cut:]
    compile_variant("walker/walker", "range", "#include <chrono>\n" + walker)
    if "--eager" in sys.argv:
        # Isolate when size rows are pinned, retaining the other #2306 changes.
        memory = (root / "src/memory/memory.cpp").read_text()
        old = "if (unknown && !allSizeRows)"
        assert memory.count(old) == 1
        compile_variant("memory/memory", "eager", memory.replace(old, "if (!allSizeRows)"))
        link("eager-probe", "range.o eager.o")
    elif "--prevint" in sys.argv:
        memory = (root / "src/memory/memory.cpp").read_text()
        old = "Term intProv = is(IntProvenance);"
        assert memory.count(old) == 1
        memory = memory.replace(old, "Term intProv = t.eq(obj, t.bv(IntProvenance, ObjBits));")
        compile_variant("memory/memory", "prevint", memory)
        link("prevint-probe", "range.o prevint.o")
    elif any(opt in sys.argv for opt in ("--prevload", "--prevbounds", "--prevnull")):
        memory = (root / "src/memory/memory.cpp").read_text()
        prior = subprocess.check_output(
            ["git", "-C", root, "show", "35f4c216b:src/memory/memory.cpp"], text=True)

        def method(source, prefix):
            pos = source.index(prefix)
            return source[pos:source.index("\n}", pos) + 2]

        if "--prevnull" in sys.argv:
            variant = "prevnull"
            prefixes = []

            def null_assignment(source):
                start = source.index("nullEq[r.id()] =", source.index("Term Memory::load(State &st, Term p, Type *ty)"))
                return source[start:source.index(";", start) + 1]

            memory = memory.replace(null_assignment(memory), null_assignment(prior), 1)
        elif "--prevload" in sys.argv:
            variant = "prevload"
            prefixes = ["Term Memory::load(State &st, Term p, Type *ty)"]
        else:
            variant = "prevbounds"
            prefixes = ["Term Memory::readable(", "Term Memory::outOfBounds("]
        for prefix in prefixes:
            memory = memory.replace(method(memory, prefix), method(prior, prefix))
        compile_variant("memory/memory", variant, memory)
        link(variant + "-probe", "range.o " + variant + ".o")
    else:
        link("range-probe", "range.o")
    sys.exit()
compile_variant("walker/walker", "query", "#include <chrono>\n" + walker)
link("query-probe", "query.o")
