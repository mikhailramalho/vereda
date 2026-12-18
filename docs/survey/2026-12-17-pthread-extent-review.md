# Pthread extent review corrections

PR #2140's module scan accepted any LLVM struct name ending in
pthread_mutex_t. A user-defined my_pthread_mutex_t therefore replaced
the real mutex extent with eight bytes, permitting an out-of-bounds
pthread_mutex_init to return a wrong TRUE for memory safety.

Type recovery now starts with the exact source debug typedef name.
Only exact union.pthread_mutex_t and struct.pthread_mutex_t module names
(and their condition counterparts) can supply or confirm the layout.
Conflicting debug and module sizes are rejected. Walker and static-global
recognition also require exact library struct or union names. The review
program and its differently named control both return UNKNOWN at 32 and
64 bits; neither returns the prior wrong SUCCESSFUL. The regression
explicitly excludes SUCCESSFUL.

Array candidates were previously proportional to the whole allocation,
including elements impossible under the pointer's index constraints.
The walker now derives an offset range from encoder facts and restricts
element expansion to that range. Remaining elements and existing ranges
are filtered with threadProves when pointer inequality can be established.
No count cap is used. Final SC domain membership, initialization, bounds,
lifetime, overlap and ordinary-access audits remain unchanged.

With a 60 second wall limit and 64-bit reachability, the b8 programs gave:

| Elements | Main wall seconds | Corrected wall seconds |
| --- | --- | --- |
| 16 | 0.225 | 0.240 |
| 64 | 0.225 | 0.216 |
| 256 | 0.223 | 0.222 |
| 1000 | 0.221 | 0.219 |

All eight measurements were SUCCESSFUL. Times include compilation and
are local guides. The first solver-only filtering attempt still took
24.52 seconds at 1000 elements; offset-range filtering removes that
cost. The new sparse-array regression allocates 1000 elements while
initializing and selecting only elements zero and one.

Native ASan/UBSan replay at 64 bits exits zero on both review programs.
The invalid writes occur inside uninstrumented libc, so sanitizer replay
does not detect them. Valgrind reports invalid eight-byte writes in
pthread_mutex_init for the counterfeit-type program and returns the
configured error exit code. This confirms its invalid-memory expectation.
The local Clang has no 32-bit ASan runtime.

The CTest selection after the final change: `100% tests passed, 0 tests failed out of 233`, Total Test time (real) =  30.95 sec; 99 skipped.

Follow-up issues: none
