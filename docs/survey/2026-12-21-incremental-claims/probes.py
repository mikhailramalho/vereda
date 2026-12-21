"""Build diagnostic binaries beside a Ninja build of 85f2a2aba."""

import shlex
import subprocess
from pathlib import Path

root = Path.cwd()
build = root / "build"
commands = subprocess.check_output(
    ["ninja", "-C", build, "-t", "commands", "vereda"], text=True
).splitlines()


def compile_variant(stem, name, contents):
    source = str(root / "src" / (stem + ".cpp"))
    args = shlex.split(next(c for c in commands if c.endswith(" -c " + source)))
    obj = args[args.index("-o") + 1]
    filename = name + ".cpp"
    (build / filename).write_text(contents)
    subprocess.run(
        [a.replace(obj, name + ".o").replace(source, filename) for a in args],
        cwd=build,
        check=True,
    )


def link(name, *extra):
    line = commands[-1].replace(" -o vereda ", " -o " + name + " ")
    assert line != commands[-1]
    assert " libvereda.a " in line
    line = line.replace(
        " libvereda.a ", " " + " ".join(x + ".o" for x in extra) + " libvereda.a "
    ).replace("link.d", name + ".d")
    subprocess.run(line, cwd=build, shell=True, check=True)


if __name__ == "__main__":
    s = (root / "src/solver/solver.cpp").read_text()
    a = """  return ask(expr);\n}"""
    assert s.count(a) == 1
    for name, block in [
        (
            "learn",
            """  auto answer = ask(expr);
  if (answer == camada::CheckResult::UNSAT && !chained)
    s.addConstraint(s.mkNot(expr));
  return answer;
}""",
        ),
        (
            "trace",
            """  auto result=ask(expr);
  fprintf(stderr,"CLAIM %p %p %llu %d %d %d\\n",(void*)&s,(void*)expr.get(),(unsigned long long)t.constraintsEpoch(),int(split),int(chained),int(result==camada::CheckResult::UNSAT));
  return result;
}""",
        ),
    ]:
        compile_variant("solver/solver", name, s.replace(a, block))
        link(name, name)

    s = (root / "src/encode/terms.cpp").read_text()
    helper = """
static std::optional<APInt> fixedMasked(Terms &t, Term x, const APInt &mask) {
  std::optional<APInt> found;
  Term guard, a, b;
  for (unsigned i = 0; i < 1024; ++i) {
    if (const APInt *v = t.constant(x))
      return found && (*v & mask) == *found ? found : std::nullopt;
    if (!t.choice(x, guard, a, b))
      return std::nullopt;
    if (!t.constant(a)) std::swap(a,b);
    const APInt *v = t.constant(a);
    if (!v) return std::nullopt;
    APInt bits = *v & mask;
    if (found && *found != bits) return std::nullopt;
    found = bits;
    x = b;
  }
  return std::nullopt;
}
"""
    pos = s.index("Ref Terms::bvand(")
    s = s[:pos] + helper + s[pos:]
    s = s.replace(
        "    // zext(e) & c is",
        """    if (ca || cb)
      if (auto bits = fixedMasked(*this, ca ? b : a, ca ? *ca : *cb))
        return bv(*bits);
    // zext(e) & c is""",
        1,
    )
    s = s.replace(
        """        // A field that is constant""",
        """        if (auto bits = fixedMasked(*this, a, APInt::getBitsSet(a.width(),lo,hi+1)))
          return bv(bits->extractBits(hi-lo+1,lo));
        // A field that is constant""",
        1,
    )
    compile_variant("encode/terms", "project", s)
    link("project", "project")

    link("both", "learn", "project")
