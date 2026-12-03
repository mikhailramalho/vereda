#!/usr/bin/env python3
"""The C library models (models-{32,64}.bc) define no function with an
attribute taken over from glibc's prototypes (models/prelude.h): no nonnull
or noalias on a parameter or the result (but a struct result's sret), and no memory effects, willreturn or
allocsize, which would let LLVM drop a model's null check or delete an unused
call with its checks. The models build runs no pass that infers attributes,
so any found here came from a header."""
import re
import subprocess
import sys

llvm_dis, *libraries = sys.argv[1:]
BAD_GROUP = re.compile(r"\bmemory\(|\bwillreturn\b|\ballocsize\(")
BAD_SIGNATURE = re.compile(r"\bnonnull\b|\bnoalias\b|\bdereferenceable(_or_null)?\(")
# glibc writes __attribute__ ((__const__)) out on these prototypes instead
# of through __attribute_const__, so models/prelude.h cannot undo it (and
# __const__ also spells the const qualifier); difftime's has it up to some
# release after 2.39 (CI's) and before 2.42; <netinet/in.h> writes it on
# the byte-order functions. Their models only compute, so const holds; an
# unused div(x, 0) losing its division check is the cost.
CONST_IN_GLIBC = {"div", "ldiv", "lldiv", "imaxdiv", "imaxabs", "difftime",
                  "ntohl", "ntohs", "htonl", "htons"}
failures = []
for library in libraries:
    text = subprocess.run([llvm_dis, library, "-o", "-"], capture_output=True, text=True,
                          check=True).stdout
    groups = dict(re.findall(r"^attributes (#\d+) = \{(.*)\}$", text, re.M))
    for signature, group in re.findall(r"^define (.*?\))[^{]*?(#\d+)? ?\{$", text, re.M):
        name = re.search(r"@([\w.$]+)\(", signature).group(1)
        # A struct returned through a hidden pointer is noalias sret by the
        # ABI, whatever the prototype says.
        result, params = signature.split("@", 1)
        parts = [result] + [p for p in params.split(", ") if "sret(" not in p]
        if bad := next((m for m in map(BAD_SIGNATURE.search, parts) if m), None):
            failures.append(f"{library}: {name}: {bad.group(0)} in its signature")
        if name in CONST_IN_GLIBC:
            continue
        if group and BAD_GROUP.search(groups.get(group, "")):
            failures.append(f"{library}: {name}: {BAD_GROUP.search(groups[group]).group(0)}")
print(f"{len(failures)} model definitions with attributes from glibc's prototypes")
print("\n".join(failures))
sys.exit(1 if failures else 0)
