# Keep implicit effects visible across analyses

On ab797da6b a memory-clobbering inline assembly store to
`slot%c0(%%rip)` with immediate 42 made the following check of
`slot42 == 1` unreachable in Vereda. Native x86-64 Clang 23 at -O0
reached the error stub and exited 42. The original verifier returned
SUCCESSFUL in 8 ms. Expanding the operand before matching global names
gave FAILED in 12 ms. These are single local runs.

Resolve named symbols from expanded inline assembly and from module
assembly, including Clang's leading byte 1 on assembler names. Andersen
must allow an escaped pointer slot to receive an unknown value even
without an ordinary LLVM use. The termination callback audit also needs
the defined function behind a name. An undeclared write invalidates the
constraint summary for every consumer, including induction.

A sanitizer report cannot store a pointer. The sequential thread
abstraction admits the shared set of reports and Andersen also keeps
pointer queries from escaping their arguments. This leaves thread
eligibility for pointer queries unchanged.

Keep linked model calls intact when the walker can intercept them.
Inlining an ordinary byte loop would erase the call site used for
range checks, formatter handling and historical pointer summaries.
The walker and induction preparation now share the historical string ABI
test. A control with an ordinary loop still expands.

Two targeted LLVM 23 CTest runs at -O1 passed 497 of 499 and 65 of 65.
The two skips were the existing FUTURE variants of
`kinduction_points_to_caller_frame_safe`.

Follow-up issues: none.
