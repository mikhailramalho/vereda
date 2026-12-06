# Renew before a resumed walk queries the solver

The test-only #390 change covers a correctness obligation that the older
fresh-solver performance fixture no longer distinguished. Product source,
models, options and solver behavior are unchanged.

At bound 1, the new fixture asserts that x*(x+1) modulo 3 is not 1, with
unsigned
x restricted to 0..15. The predicate remains nonconstant in prepared IR and
requires an UNSAT safety query. The constant true unwind claim needs no later
query, leaving that safety query asserted on the nonincremental solver used by
--fresh-solver. A resumed walk must renew that instance before querying it.

At bound 2, a memset writes a four-byte ordinary buffer with symbolic length
3 or 4. Its first byte must become 7. The walker asks single(length) whether a
unique size is known. A stale UNSAT solver can incorrectly return candidate 0,
or deem a guard infeasible, instead of recognizing the nonunique valid size.
The read adds a volatile qualifier to an ordinary object, keeping it in IR
without writing through a cast-away volatile qualification.

## Exact mutation proof

Both isolated checkouts start at main
25febe36d7aedef77d4ed599212eefa073e4e3b8. The mutation changes only the
statement
inside the existing resumable-state branch in src/driver/main.cpp:

```diff
 if (solverUsed) {
   if (state->resumable())
-    terms.renew();
+    (void)0; // Mutation: omit only renewal before resume.
   else
     state.reset();
 }
```

Models are copied from the main build to the mutant and checked byte-identical.
Both builds use LLVM 23.1.6 and the same RelWithDebInfo configuration. Each run
uses incremental BMC, k-step 1, max-k-step 3 and disabled array-loop summaries.
No dump option, backend tracing, timing threshold or test hook is needed.

| Mode | Word bits | Main | Mutant |
| ---- | --------- | ---- | ------ |
| fresh | 32 | SUCCESSFUL | FAILED at resumed buffer assertion |
| fresh | 64 | SUCCESSFUL | FAILED at resumed buffer assertion |
| kept | 32 | SUCCESSFUL | SUCCESSFUL |
| kept | 64 | SUCCESSFUL | SUCCESSFUL |

All eight results are reproduced using the final regression file and its four
RUN lines. Main resumes at bounds 2 and 3. The fresh mutant fails at bound 2;
the arithmetic safety property remains SUCCESS. Thus failure distinguishes the
missing renewal from arithmetic or memory-extent errors. The kept-mode controls
use temporary assumptions and do not retain the offending phase query.

The separate mutation checkout and exact patch, build commands, source/model
hashes and full commands/logs are preserved as local validation artifacts. The
mutation is not part of this change.

## Validation

The focused solver/resume selection passes 67/67 configurations in 2.79 seconds.
The own suite selects 1968: 1967 pass, one existing path_facts_late_branch case
skips and none fail, in 107.76 seconds.

A native host harness executes all 32 combinations of x and length choice using
Clang 23.1.6 with ASan and UBSan, and passes. No heap is allocated by the
fixture;
leak detection is disabled because the sandbox prevents LSan's ptrace mechanism.
The verifier separately covers both 32-bit and 64-bit targets.

No imported or performance sweep is needed for this test-only addition. This
fixture detects an incorrect answer when renewal is removed; it does not claim
that fresh solving is faster or cheaper than keeping an instance. That distinct
performance-coverage question remains #441.

Follow-up issues: #441.
