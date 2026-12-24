# Read declarations when exporting a global invariant

Clang's JSON declaration dump previously ran before the verifier started on
C unreach-call induction runs with a witness. A violation, an inconclusive
walk and a local-only proof can all finish without asking which C global a
debug location names.

The driver requests the linked declaration file on the first global lookup.
A private socket connects it to the front end. Closing the socket after the
atomic rename also releases any parallel readers. The binary can still read
a supplied declaration file directly. Witness bits, debug locations, race
locations and violation traces have their original compilation paths.

Each unit retains its original syntax command, source identity and a digest
of its preprocessed input including macro definitions, or the physical
compiler input for a .i file. The front end checks the digest before and
after the AST dump. Changes such as a modified header or a time-dependent
macro can therefore omit a predicate. Other units keep their evidence.
Linked shadowing, type and linkage checks still run on the same AST records.

## Measurements

Compared release builds at d403524df and this change on eca-rers2012 with
LLVM 23, -m32 --property unreach-call --incremental-bmc --k-induction
--max-k-step 1 --witness out.yml. Limits apply only to this measurement.

| Input | Before | After |
| --- | --- | --- |
| Problem07_label20.c, 80 s | Still dumping declarations before loading IR | Reached the inductive step at k = 1 |
| Problem01_label00.c, median of three | TRUE, 1.00 s | TRUE, 1.10 s |
| Problem01_label20.c, median of three | UNKNOWN, 3.00 s, 86736 KiB | UNKNOWN, 2.90 s, 66468 KiB |

Both large runs reached the measurement deadline. The old frontend used
336092 KiB before timeout. Reaching the verifier brings its own memory
cost, including around 790 MiB for the base walk. Correctness proofs that
use globals still pay for an AST dump and the extra snapshot checks.

## Witness checks

All eight linked comparisons (safe and unsafe, 32 and 64 bits, ordinary
and parallel induction) gave identical YAML after removing creation time
and UUID. The linked regression observes one dump per unit on the proof
and zero on the violation. Changing a header between compilation and
verification removed only the affected unit's assertion. The unchanged
unit still supplied its predicate.

Follow-up issues: none
