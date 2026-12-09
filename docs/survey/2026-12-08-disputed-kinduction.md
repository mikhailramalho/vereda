The four disputed k-induction tests now expect VERIFICATION FAILED in CORE mode.
No verifier code or proof path changed. No new C regression was needed.
The existing four tests retain their source and RUN flags.

All commands used CPUs 0-19 in this worktree. A fresh Ninja build used LLVM
23.1.6 and /tmp/claude-1000/deps. Each front-end run used gnutimeout with
SIGKILL at 300 seconds. Logs and native replay sources are under scratch/.
The four front-end wall times were 0.14, 0.14, 0.19 and 0.14 seconds, in the
order linear_search, insertion_sort, github_5188_bounded and github_10240.
Vereda reported FAILED on all four, using 40, 40, 42 and 37 MB peak memory.

linear_search reports SIZE = 0 and an out-of-bounds store on line 18.
The undeclared __VERIFIER_nondet_uint has implicit int return type here.
A stub returning -2 makes signed division by 2 plus 1 equal zero.
Clang with -fsanitize=address,undefined -g reports the zero VLA bound,
then the same out-of-bounds store when UBSan recovery is enabled.
Vereda is right for this source. Declaring the function unsigned changes it.
The array also contains uninitialized elements; that was not repaired.

insertion_sort reports SIZE = 2147483648 and an allocation exceeding
PTRDIFF_MAX on the 32-bit target. SIZE is an uninitialized automatic value,
so the source already has undefined behavior before the sorting loops.
The replay replaces only that initialization with a nondet stub returning
the reported value. A 64-bit sanitizer build reports stack overflow while
allocating the 8589934592-byte VLA. This supports FAILED, not SUCCESSFUL.
An exact 32-bit native replay remains unconfirmed: LLVM 23 and system clang
lack 32-bit ASan archives. Linking clang instrumentation to the installed
32-bit GCC sanitizer libraries succeeds, but execution receives SIGSYS in
this sandbox. The 64-bit replay does not validate the exact 32-bit check.

github_5188_bounded reports x = INT_MAX initially and masked b = 207.
A main-side stub returns these entry arguments in order. Native UBSan
reports signed overflow at line 12: 2147483619 + 207. This is addition
10374318. Masking b does not bound the number of additions. Vereda is right.
The printed summary state has prod = 2147483624 and x = 435721319;
it is not the first concrete overflowing iteration of this native replay.
The entry values still produce a real violation at the reported addition.

github_10240 has no nondeterministic inputs. The native program reaches
assert(beta != 0.0f) with beta = 0 after 1000 iterations and aborts.
Vereda is right. ESBMC UNKNOWN is incomplete, not an unsound safety verdict.
No ESBMC executable was run; its supplied verdicts were the comparison.

The vereda label ran 3467 tests: 3462 passed, 5 skipped, 0 failed in
356.91 seconds. The kinduction name subset ran 216 tests: 189 passed,
27 skipped, 0 failed in 15.32 seconds.
The four changed imported tests passed separately in 1.77 seconds.
CTest uses -j16 with generated PROCESSORS=4 properties to allow at most four
concurrent tests. Each test command is wrapped in gnutimeout. These generated
build-only settings are not source changes.

Follow-up issues: #1146 (concrete accumulator states in traces). The 32-bit
native replay of insertion_sort was not filed: its SIZE is read uninitialized,
which is undefined behaviour on any target.
