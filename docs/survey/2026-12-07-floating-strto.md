Floating string conversions for issue #1121.

models/stdlib.c now models strtod, strtof, and strtold, plus their glibc
__strtod_internal, __strtof_internal, and __strtold_internal entry points.
A shared helper reads through the string terminator. It chooses an offset
from zero through the string length and writes that pointer through a
non-null endptr. Each function returns a nondeterministic value of its own
type. A range error may set errno to ERANGE; success leaves it
unchanged. The model does not parse the subject sequence.
This prevents a bodyless-call summary from inventing a null end pointer.

8 regression entries cover both -m32 and -m64. A symbolic selector
covers the 6 entry points. The safe cases dereference the end pointer,
overwrite an initially past-end pointer, handle an empty string, and pass a
null endptr. The false cases read beyond the terminator, pass an
unterminated array with null endptr, or pass past-end endptr storage.
Both model bitcode files built. All 8 regression entries passed.

Native ASan and UBSan runs exercised all 6 selectors in all 8 sources
on the 64-bit host ABI. The 12 safe executions passed. With the model
helper instrumented, the 36 invalid executions reported only the
intended stack overflows. With libc, ASan caught the 12 post-terminator
reads but did not instrument the invalid accesses inside libc. LeakSanitizer
was disabled because the sandbox uses ptrace. Native -m32 sanitizer linking
was unavailable because Clang lacks the i386 ASan runtime.

Measurements ran on CPUs 20-29 with at most 2 verifiers on 2026-12-08.
The benchmark search found 9260 preprocessed files containing the names,
including declarations. 20 files with call sites and YAML properties
were selected. scratch/selection.json records their properties and models.
The sweep uses a 60-second timeout. The baseline controller allowed 5
seconds for process cleanup. scratch/comparison.md records every verdict
and observed duration. Redis used valid-memsafety and -m64. Its baseline
was FALSE_DEREF in 13.46 wall seconds. The changed model timed out at 120 seconds
without a violation; its controller finished cleanup after 125 seconds.

The baseline sweep had 1 wrong FALSE_DEREF, 1 expected FALSE_REACH, and
18 timeouts. After the change it had 1 expected FALSE_REACH and 19 timeouts.
Redis was the only verdict change. No wrong after verdict or FAILED to
SUCCESSFUL transition was observed against the selected YAML properties.

The full -L vereda -j8 run took 1029.03 seconds. It had 3268 passes,
3 skips, and 12 harness failures. The scratch timeout wrapper initially hid
the saved Rust compiler path and created a process group that the progress
flush test could not stop. After fixing the wrapper, all 12 affected entries
passed in 4.08 seconds. The combined result is 3280 passes and 3 skips.
CTest PROCESSORS was set to 4 in the generated file so -j8 ran at most
2 tests at once. The separate -R kinduction -j8 run took 21.76 seconds,
with 71 passes, 28 skips, and no failures across 99 entries.

Parsing the subject sequence was not attempted, and the locale and wide
variants remain unmodelled.

Follow-up issues: #1125
