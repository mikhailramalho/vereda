# Which bound-one driver queries shrink when memory definitions follow the checks?

The conservative slice reproduces the entire usb-storage and zoran dumps byte for byte. Only znet sheds memory definitions. Of its 34 copy-data and copy-provenance arrays, 12 are reachable and 22 can lose all their read equations. This cuts the file from 4,159,879 to 3,625,853 bytes.

## Inputs and query

The measurements use main at `bd20445e`, Clang 23 and the preprocessed input named by each task YAML. All three specify LP64 and the reachability property `unreach-call.prp`. The two Linux 3.4 tasks are the `32_7_cilled_const_ok` usb-storage and `32_1_cilled_ok_nondet` zr36016 variants. The consumption task is the `32_7a` znet variant. The frontend used `-m64 --property-file <property> --dump-smt-only --max-k-step 384 --k-step 384`. Each walk emitted just bound one with loops still open. The maximum retains main's ordinary finite-loop unrolling horizon.

The checked assertion in the dump is the disjunction of safety violations and loop cuts. The ordinary verifier can ask about individual checks separately. A satisfying assignment for the disjunction can reach just a cut. Proving the disjunction unsatisfiable at one bound would also require interpreting the bound and the remaining verification obligations before claiming a task verdict.

## Closure over the emitted SMT

The standalone diagnostic reads the one-command-per-line dump. It indexes every named `define-const` and every direct equation for a read of a fresh `copy#` or `copy_provenance#` array by its defining symbol. These equations instantiate a total copy function at an observed index, reading the pre-copy source within the copied range and preserving the previous destination outside it. One such function supplies consistent values even when two symbolic indices coincide. The diagnostic keeps other assertions as roots, including the final checked assertion, layout, assumptions, guards and any unrecognized equation.

From those roots it visits every referenced definition, including references inside local lets, stores, selects, index expressions and both arms of conditionals. Reaching a copy array activates **all** its indexed equations, and processing those equations can activate further definitions. It leaves declarations and solver commands in place and preserves the order and text of retained commands. The only omitted assertions in these dumps were znet copy-read equations. In particular zoran's havoc arrays occur in retained terms. Merely declaring a fresh havoc array provides no removable assertion.

Each cell gives full → cone counts. Definitions are named SMT constants. Assertions include the checked assertion and copy equations. Operator counts are printed occurrences with SMT sharing intact.

| Task (expected) | Definitions | Assertions | select | store | ite |
|---|---:|---:|---:|---:|---:|
| usb-storage (FALSE) | 234,940 → 234,940 | 4,453 → 4,453 | 32,749 → 32,749 | 37,312 → 37,312 | 487,904 → 487,904 |
| zr36016 (TRUE) | 34,186 → 34,186 | 264 → 264 | 82,640 → 82,640 | 5,273 → 5,273 | 253,299 → 253,299 |
| znet (TRUE) | 18,847 → 16,026 | 3,649 → 2,644 | 26,950 → 22,121 | 6,480 → 6,464 | 27,144 → 21,459 |

For usb-storage the final assertion alone reaches 232,454 named definitions. For zr36016 it reaches only 6,364, yet retaining the semantic constraints brings back every definition. For znet the final assertion alone reaches 1,945. Keeping the other roots brings back 2,464 of the 3,469 copy equations, as well as all 180 other assertions. A slice rooted solely at the disjunction would substantially overstate the savings.

## Solver measurements

Bitwuzla 0.11.1 and Z3 5.5.0 each read each file in a fresh process, with two solver processes at a time. Wall time includes parsing and solving. Each run had a 300 s kill deadline. Even the byte-identical pairs were timed independently.

| Task | Bitwuzla full | Bitwuzla cone | Z3 full | Z3 cone |
|---|---:|---:|---:|---:|
| usb-storage | 300 s timeout | 300 s timeout | 300 s timeout | 300 s timeout |
| zr36016 | 300 s timeout | 300 s timeout | 300 s timeout | 300 s timeout |
| znet | 300 s timeout | 300 s timeout | 300 s timeout | 300 s timeout |

These measurements give no evidence that query-rooted definitions alone would answer any of the three tasks within 300 s. Two queries cannot benefit from this slice at all. The third retains 6,464 of 6,480 stores, and both solvers still time out. Timeouts give no speedup ratio. The result applies to the combined bound-one queries measured here. How much an individual safety or cut query would shrink remains open.

Follow-up issues: #1600, measure the verifier’s individual safety and loop-cut queries before deciding whether to implement query-rooted memory definitions.
