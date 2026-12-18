"""Generate the paired inputs and logs for the compiler metadata survey."""

from pathlib import Path
from statistics import median
import re
import subprocess as sp
import sys
import tempfile

root = Path.cwd()
binary = root / "build/vereda"
llvm = Path(sys.argv[1]).resolve()
error = "static int __attribute__((used)) hidden(void){reach_error();return 1;}"
spawn = """void *w(void *p){return p;}
static void __attribute__((used)) hidden(void){pthread_t t;pthread_create(&t,0,w,0);}
int main(void){return 0;}"""
closed = error + """int ok(void){return 0;} int ok2(void){return 1;}
int main(int n,char**v){int (*p)(void)=n?ok:ok2;return p();}"""
cases = {
    "thread": ("termination", spawn),
    "cleanup": ("valid-memcleanup", spawn),
    "open": ("unreach-call", error + "extern int (*fp)(void);int main(){return fp();}"),
    "closed": ("unreach-call", closed),
    "live": ("unreach-call", closed.replace("n?ok:", "n?hidden:")),
    "model": ("unreach-call", "static int __attribute__((used)) hidden(char*p){return strlen(p);} int main(){return 0;}"),
    "scalar": ("unreach-call", "static int __attribute__((used)) x;int main(){x=42;return x;}"),
    "data": ("unreach-call", "static int __attribute__((used)) x[12]={1,2};int main(){if(x[0]==1)reach_error();}"),
    "leak": ("valid-memsafety", "static int __attribute__((used)) x[12]={1,2};int main(){malloc(2);return 0;}"),
    "bounds": ("valid-memsafety", "int a[2];int main(){volatile int i=3;return a[i];}"),
    "bytes": ("valid-memsafety", "char bytes[sizeof(void*)];int main(){void*p=malloc(10);memcpy(bytes,&p,sizeof p);return 0;}"),
    "ptr": ("valid-memsafety", "void *keep;int main(){keep=malloc(10);return 0;}"),
    "witness": ("unreach-call", "int main(){\nreach_error();\nreturn 0;}"),
    "ident": ("all", "int x,y;int main(){return &x < &y;}"),
}
for n in (1, 64, 256):
    functions = "".join(f"static int __attribute__((used)) h{i}(void){{return {i};}}\n"
                        for i in range(n))
    cases[f"scale{n}"] = ("unreach-call", functions + "extern int (*fp)(void);int main(){return fp();}")

out = Path(tempfile.mkdtemp(prefix="metadata-"))
print(out)
for name, (prop, body) in cases.items():
    source = name + ".c"
    (out / source).write_text("#include <pthread.h>\n#include <stdlib.h>\n#include <string.h>\n"
                              "extern void reach_error(void);\n" + body + "\n")
    if name in ("bounds", "bytes", "ptr", "open", "closed", "live", "thread"):
        for mode in (["original", "unmarked"] if "used" in body else ["original"]):
            path = out / (name + "-" + mode + ".c")
            data = (out / source).read_text()
            path.write_text(data if mode == "original" else data.replace("__attribute__((used))", ""))
            run = sp.run([sys.executable, root / "vereda.py", "--bin", binary, "--clang",
                          llvm / "clang", "--property-file", root / f"tests/vereda/properties/{prop}.prp",
                          "--unwind", "3", path], cwd=out, capture_output=True, text=True)
            assert run.returncode in (0, 1, 2), run
            path.with_suffix(".log").write_text(run.stdout + run.stderr)
            print(path.name, run.returncode, re.findall(r"^(TRUE|FALSE.*|UNKNOWN)$", run.stdout, re.M))
    ir = sp.check_output([llvm / "clang", "-g", "-O1", "-Xclang", "-disable-llvm-passes",
                          "-fno-builtin", "-S", "-emit-llvm", source, "-o", "-"], cwd=out, text=True)
    if "@llvm.compiler.used" in ir:
        variants = {"none": re.sub(r"^@llvm\.compiler\.used .*\n", "", ir, flags=re.M),
                    "compiler": ir, "used": ir.replace("@llvm.compiler.used", "@llvm.used")}
    elif name == "ident":
        variants = {"clang": ir, "noident": re.sub(r"^!llvm\.ident = .*\n", "", ir, flags=re.M)}
    else:
        variants = {"debug": ir, "noattach": re.sub(r"^(@.*), !dbg !\d+$", r"\1", ir, flags=re.M),
                    "strip": sp.check_output([llvm / "opt", "-S", "-strip-debug", "-o", "-"],
                                             input=ir, text=True)}
    for variant, text in variants.items():
        stem = name + "-" + variant
        (out / (stem + ".ll")).write_text(text)
        cmd = [binary, "--property", prop, "--unwind", "3", stem + ".ll"]
        if name == "witness":
            cmd += ["--witness", stem + ".yml"]
        dump = sp.check_output(cmd + ["--dump-ir-only"], cwd=out, text=True)
        (out / (stem + ".ir")).write_text(dump)
        times = []
        for _ in range(5 if name.startswith("scale") else 1):
            result = sp.run(cmd, cwd=out, capture_output=True, text=True)
            assert result.returncode in (0, 1, 2), result
            log = result.stdout + result.stderr
            (out / (stem + ".log")).write_text(log)
            times.extend(map(float, re.findall(r"Total time: ([0-9.]+)", log)))
        print(stem, result.returncode, re.findall(r"^(TRUE|FALSE.*|UNKNOWN)$", log, re.M),
              re.findall(r"\d+ checks?", log)[:1], len(re.findall(r"call .*?@h\d+\(", dump)),
              median(times) if times else "-")
