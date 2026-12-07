# Static memory proofs for local globals (#941)

The sufficient memory proof (`analysis::provesMemorySafety`, #904, with
constant byte offsets since #1005) answered TRUE without walking only when
every access went to a fixed entry alloca. A program updating a static
global scalar in a nondeterministic loop still went to the walk, which gave
UNKNOWN at bound 1.

`location()` now also resolves mutable globals with local linkage, an
integer, float, zero or byte-array initialiser, address space 0, and no
thread-local storage, external initialisation, section or COMDAT, through
instruction and constant-expression byte GEPs. Each prefix's constant offset
must stay within the object's extent (one past is allowed to form, not to
access), the access must fit, and its alignment must follow from the
global's alignment and the offset. Constant globals, globals other modules
may define, pointer storage, pointer parameters, memory intrinsics, unknown
calls and checker helpers still go to the walk. Such objects have static
lifetime (C11 6.2.4p3), and the program then allocates and frees nothing,
so valid-free and valid-memtrack hold trivially and valid-deref follows from
the access checks.

Four `fixed_global_*` tests (a safe scalar and byte-offset loop under both
memory properties at both widths; a one-past write, an invalid write in a
callee and a heap block kept under memcleanup, which must stay FAILED) and
new analysis unit cases (extent limits, truncated indices, partial and
misaligned accesses, lifetime markers, unknown calls, excluded kinds of
global).

Audit over the current CI memory manifest (6,471 property/task pairs at
sv-benchmarks 033f2a20, rebuilt with `contrib/benchexec/ci.py`; each pair
prepared once with main and analysed by both versions on the same IR): the
accepted set is unchanged, 69 pairs, none expected false. So no benchmark
task gains; the four new test configurations go from UNKNOWN to SUCCESSFUL.
Of the 79 expected-true termination-memory-alloca tasks, 30 stay unproved,
28 of them because their string helpers keep `__vereda_check_deref` calls:
those need summaries for pointer-parameter callees and memory intrinsics.
The own suite passes (2,465), as do the imported memory, alloca and scope
tests.
