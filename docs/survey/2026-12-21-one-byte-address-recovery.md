# One-byte objects in integer address recovery

## Why the scan can do less work

On `9a889fcb0`, the first vmwgfx main3 walk entered the full address scan 2,516 times. A diagnostic count over the exposed objects at those entries saw 738,823 candidate slots. Of these, 392,496 were code and 367,336 were observed code. An arbitrary integer can name a function or its one-past address, so excluding all code from recovery would change the program.

The scan already maintains a map from an observed starting address to its winning object. Once it has counted two observed candidates, the final lookup will use that map whenever it finds a start. For an observed one-byte function or static object in this map the ordinary range test has exactly one other possible match, its one-past address. Equality with the endpoint handles this case directly. A run of those matches can select its base just once because each match implies the same base, the input address minus one in the pointer width. Object IDs still update in scan order. The delayed base selection is applied before any ordinary selection and at the end of the scan.

This retains lazy layout, existence guards, the preference for a starting object at a shared boundary and both possible offsets. A different address-existence callback, a possibly freed object, an unobserved object or a heap or stack object still takes the normal path. In particular a heap's separate selector for memory tracking remains unchanged.

An alternative used a disjunction of two equalities at every unaligned one-byte object. It left 1,304,936 printed `ite` occurrences and grew the first query from 144,380,219 to 144,799,594 bytes. The retained change instead removes duplicate start checks and groups the selected bases.

## Main3 measurements

Release, LLVM 23.1.6, Camada 0.27 and Bitwuzla 0.11.1. Both LDV tasks used the LP64 wrapper with incremental BMC, k-induction and unreach-call, an external 300 s limit and 5,859,375 KiB virtual address space. Main3 is the vmwgfx task in ldv-linux-3.4-simple and main2 is in ldv-consumption. The integration pair applied the source changes of #2383 (`51662e2fd`) to both builds of current main. Reported times vary with machine load.

| Main3 | Main | Change | Main with #2383 | Change with #2383 |
|---|---:|---:|---:|---:|
| Walk seconds | 76.14 | 77.54 | 26.93 | 23.67 |
| Peak walk MiB | 2802 | 2451 | 2198 | 1996 |
| First query bytes | 144,380,219 | 134,729,683 | 102,021,472 | 92,370,936 |
| Printed `bvule` occurrences | 539,127 | 244,079 | 539,127 | 244,079 |
| Printed `ite` occurrences | 1,304,297 | 1,164,783 | 895,643 | 756,129 |
| Wall seconds to OOM | 179.69 | 150.46 | 99.40 | 93.59 |
| Peak RSS KiB | 5,132,600 | 5,118,512 | 4,356,552 | 4,228,840 |

A separate capture linked a wrapper around the first bare `bitwuzla_check_sat` and printed the formula immediately before solving. On the #2383 integration pair, the two captures replayed through the linked C API, with model production enabled and permanent CNF scope. For this diagnostic only, disabling normalization on both let both bit-blasts finish within 8 GiB. The solver built 161,194,257 and 130,904,974 AND gates respectively, down 18.8%. Its memory reading just before SAT initialization fell from 5,706 to 4,462 MiB. Both replays ran out of address space during clause generation. The second got farther and peaked higher, 8,192,516 versus 6,481,596 KiB. No solver setting changes in Vereda.

## Main2 and controls

The vmwgfx main2 walk timed out on main (300 s, 4,669,028 KiB peak RSS) and ran out of memory with this change (283.41 s, 5,361,856 KiB). These runs reached different points in the walk. With #2383 applied to both builds, main2 ran out of memory during the walk after 236.24 and 236.04 s, with peak RSS of 5,375,736 and 5,360,788 KiB. Neither vmwgfx target gained a verdict. On the same CPU, a diagnostic stop on entry to pointer graph 12 gave 37.03 versus 36.68 billion mean user instructions and 335,884–336,664 versus 331,944–332,260 KiB peak RSS. Runs in main, change, change, main order took 8.51, 8.31, 8.31 and 8.41 seconds.

The following controls also ran in main, change, change, main order. Both LDV controls used LP64 with unwind 1, no unwinding assertions and unreach-call. Numbers include the front end. The 27_exStbFb timings varied with machine load, so I repeated the pair.

| Input | Main wall seconds | Change wall seconds | Mean user instructions in billions | Both verdicts |
|---|---|---|---|---|
| ldv-consumption ttm main5 | 0.70, 0.70 | 0.70, 0.70 | 1.575 / 1.567 | SUCCESSFUL at bound 1 |
| ldv-consumption vmwgfx.ko-main | 1.10, 1.10 | 1.10, 1.10 | 2.341 / 2.337 | SUCCESSFUL at bound 1 |
| esbmc-unix2/27_exStbFb defaults | 3.20, 2.10 | 3.61, 3.21 | 6.899 / 6.865 | FAILED |
| 27_exStbFb repeat | 2.40, 2.40 | 2.30, 2.30 | 6.902 / 6.865 | FAILED |

At 32 and 64 bits the solver checked the compact selector against a direct modular offset specification, with symbolic integer input, a conditional byte and adjacent code and data. It also checked that the intended shared-boundary and one-past cases have models. Both builds proved the indirect-call test and found the wrong return value in its false twin. The counterexample witnesses matched after removing timestamps and UUIDs. The focused suite had 124 passes and two existing KNOWNBUG skips for layout_onepast_deref_loaded_fail.

Follow-up issues: none
