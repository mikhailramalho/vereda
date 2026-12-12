# Checking usb-storage's reach-error disjuncts separately

## Query construction

The LP64 usb-storage bound-one dump from `bd20445e` contains one reach-error check and nine cuts. The earlier cone measurement identified the check in a labelled dump of the same walk. Its ordinary dump was byte-identical to main's. This experiment takes the eight operands of the reach-error check's outer disjunction, in left-to-right order, and checks each in a fresh process. An arm is a Boolean alternative at the error site. It may still combine several paths internally.

For **(a)**, replace the final safety-or-cut assertion with the arm and keep all 4,452 semantic assertions in their original order. Remove only unreferenced named definitions. For each arm, expanding its new spelling through the original definitions and local lets reproduced the labelled operand exactly. In particular arm 0 is `@def15294`, which requires harness selector 4, a clear flag bit masked by 16, and a nonnegative reset-lock result. SAT on (a) satisfies a reach-error obligation in the original bounded encoding. It cannot be explained by reaching an unwind cut.

For **(b)**, expand the named definitions to collect *declared free symbols*, including arrays and their index expressions. Starting with an arm, retain each semantic assertion sharing any symbol, add all its symbols and iterate to a fixed point. Each of the eight arms already directly shares a symbol with 3,875 assertions. Closing transitively adds no more assertions. Counting only named definitions in common would miss dependencies through declarations such as `bases`.

The omitted 577 assertions all have the form `(= (select sizes k) v)`, where the 577 keys are distinct 32-bit literals and each value is a 64-bit literal. The symbol `sizes` appears in no retained assertion or reachable definition. Given **any** model of the retained formula, start with a constant array of 64-bit zeros, store the 577 required values at their literal indices, and interpret `sizes` as that array. Every omitted row now holds and every retained term has its previous value. Unused named definitions can be evaluated in their original definition order. This establishes model extension for the whole omitted conjunction. Symbol disjointness by alone leaves the satisfiability of the omitted conjunction to be checked.

Thus (b) removes 75,010 bytes and zero reachable definitions per arm. A bytewise comparison against (a) with just those 577 rows removed reproduced every (b) file. The 3,968-definition reset expression becomes a 218,205-definition, approximately 39 MiB query under either treatment. Keeping the reset expression by itself would also discard the connected allocation, path and read-only restrictions.

| Arm | Original expression or distinguishing operands | Definitions in arm | Definitions with semantics, (a) and (b) |
|---:|---|---:|---:|
| 0 | `@def15294`, callback-4 reset | 3,968 | 218,205 |
| 1 | `@def18232` | 6,888 | 218,205 |
| 2 | `@def29305 AND @def29892` | 18,535 | 218,205 |
| 3 | `@def32807` and negated unsigned comparison involving `malloc_succeeds#2` | 18,548 | 218,205 |
| 4 | `@def18218 AND @def32806` | 6,881 | 218,205 |
| 5 | `@def32821` and negated unsigned comparison involving `malloc_succeeds#4` | 18,557 | 218,205 |
| 6 | `@def18212 AND @def32820` | 6,877 | 218,205 |
| 7 | `@def224112 AND NOT @def224113`, merged guard and Boolean | 206,053 | 218,212 |

## Solver measurements

Bitwuzla 0.11.1 and Z3 5.5.0 read each query in a fresh process. Times are wall seconds including parsing, with a 300 s kill deadline and two concurrent solver processes. Model generation was enabled throughout. For the reset arm the file requests the selector, flag test, lock result and arm value after check-sat.

| Arm | (a) Bitwuzla | (a) Z3 | (b) Bitwuzla | (b) Z3 |
|---:|---:|---:|---:|---:|
| 0 | timeout 300.00 s | timeout 300.00 s | timeout 300.00 s | timeout 300.00 s |
| 1 | timeout 300.00 s | timeout 300.00 s | timeout 300.00 s | timeout 300.00 s |
| 2 | timeout 300.00 s | timeout 300.00 s | timeout 300.00 s | timeout 300.00 s |
| 3 | timeout 300.00 s | timeout 300.00 s | timeout 300.00 s | timeout 300.00 s |
| 4 | timeout 300.00 s | timeout 300.00 s | timeout 300.00 s | timeout 300.00 s |
| 5 | timeout 300.00 s | timeout 300.00 s | timeout 300.00 s | timeout 300.00 s |
| 6 | timeout 300.00 s | timeout 300.00 s | timeout 300.00 s | timeout 300.00 s |
| 7 | timeout 300.00 s | timeout 300.00 s | timeout 300.00 s | timeout 300.00 s |

Neither solver returned SAT or UNSAT on any arm in either variant. In particular (a) did not find the known reset-path counterexample in 300 s with either solver. A timeout gives no verdict on arm feasibility. The eight-way split and the sound size-table projection did not bring the bounded queries within budget.

## Where Vereda could split the query

In the measured revision, the walker handles `reach_error` by passing the current guard to `assertion`. That calls `claim` with the instruction and check kind as the key. Another visit to the same instruction ORs its violation term into the existing check. The trace already records the violation term for each visit and the index of the source check. A per-context implementation could retain those terms alongside one source check and issue each as a solver assumption, with the original semantic constraints active. Any SAT arm suffices for that source check. Discharging the check requires UNSAT for every arm. Checkpoints, loop replay, induction assumptions and witness selection would have to preserve the same association.

For these particular eight alternatives the solver could instead split the top-level Boolean OR directly. Main already has a narrower mechanism in `checkJoined` and `Terms::joinedFailure`: it recognizes a conjunction of an incoming path disjunction and a common negated success condition. The top-level OR of repeated reach-error visits does not match that shape. A persistent solver could share the 218,205-definition semantic context across calls. This measurement times independent files and processes.

A visit can already contain many paths. At block entry, `anyGuard` ORs incoming arrival guards and `merged` joins their memory states. At a call return the walker similarly joins return guards, chosen values and memory. Arm 7 alone reaches 206,053 definitions. To separate predecessors within such an arm, the walker would need to retain the predecessor guard **and its corresponding value and memory state**, or specialize the merged expression under that guard. Choosing an edge while dropping layout, read-only or alias restrictions would change the obligation. The measured sizes distinguish two costs: eight alternative solver assumptions, versus the 3,875 connected semantic assertions already needed by the conservative symbol-based projection of each alternative.

For zr36016, a labelled rerun reproduced its original bound-one dump byte for byte. It reported exactly two checks, both unwinding checks, at `zr36016_basic_test:1245` and `main:2383`. There is no bound-one reach-error arm to accelerate this way. Splitting a cut would be a different experiment and would still have to discharge every alternative to show the cut unreachable. The earlier zr36016 measurement found that the semantic roots alone retain 34,169 of 34,186 definitions. These observations establish no unbounded TRUE verdict.

Follow-up issues: #1600, determine which connected semantic restrictions can be specialized under the reset guard while preserving its models.
