# Stop replay when the walk never reads its floating input

The unreach-call driver considers floating inputs anywhere in the module.
A private trial fixes every integer input to zero and every floating input
to one candidate. The next trial starts with a fresh BMC state. Until the
first floating substitution, nothing in the walk depends on which floating
value was chosen. After an unsuccessful trial that never read this value,
we can go straight to ordinary verification.

Each trial shares a sticky use flag across walker options. Set it before
conversion, including for an uninitialised stand-in in a nested call.
Even a speculative read counts. An earlier override could select the path
to another input, so a trial producing zero checks alone says nothing
about the next value. A caught unsupported exception in the outer loop
continues as before. No probe can prove safety. The symbolic search can
still reach other paths when integers are unrestricted.

## Measurements

Compared against 85f2a2aba with LLVM 23.1.6, RelWithDebInfo and
SV-Benchmarks eb5dbd4c. Compile sqlite/sqlite_merged_comb.i via the
LP64 front end for unreach-call and retain the bitcode. Run each binary
on CPU 26 with `--property unreach-call --k-induction --max-k-step 2 sql.bc`.
Stop at the first loop invariant candidate message and sum the preceding
walk times. Run order was change, base, base, change.

| Version | Private walks | Sum of walk times (s) | Wall to first invariant candidate (s) |
|---|---:|---:|---:|
| Base | 98 | 74.774, 66.500 | 95.201, 87.956 |
| Change | 1 | 0.645, 0.571 | 15.920, 13.965 |

Both reached the same first candidate. SQLite specifies branch coverage
and serves here as a stress input. The measurements end before a verdict.

Under k-induction with unreach-call, the integer-gated error regression
went from 19 main walks to 2 and still failed on the symbolic walk. The
nested stand-in regression still found candidate 3 on walk 16. Both
regressions run at -m32 and -m64. The four aws-c-common hash table init
harnesses kept their counts and verdicts. Both bounded and unbounded
originals succeeded in 19 walks and both negated cases failed on input 0.

The CTest selection `vereda/.*(float|probe|candidate)|esbmc/.*float`
passed 227 tests with five imported skips.

Follow-up issues: none
