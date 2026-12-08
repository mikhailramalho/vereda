# Witnesses for k-induction (#37)

`vereda.py --property-file unreach-call.prp file.c --k-induction` stopped with
"--k-induction needs incremental BMC and unwinding assertions; witnesses and
SMT dumps are not supported", because vereda.py passes `--witness witness.yml`
under unreach-call and the driver refused the pair. None of k-induction's TRUE
answers could count at SV-COMP.

## What stood in the way

Little. A FALSE under `--k-induction` comes only from the base case, the same
`bmc()` call incremental BMC makes, so its model is a path from `main` and
the violation witness is the usual one. The inductive step runs on its own
solver with an empty violation callback: a satisfiable step only asks for a
larger bound, so its havocked model is never printed or written. The refusal
guarded nothing that was not already kept apart.

The real gap was elsewhere: Vereda wrote no correctness witness for any TRUE
answer, with or without `--k-induction`. Under `--property-file` a TRUE run
left no `witness.yml` at all.

## The rules

SV-COMP 2027's rules page (https://sv-comp.sosy-lab.org/2027/rules.php, read
2026-12-07) still says of scoring only that it "remains also the same as in
SV-COMP 2026" and that the text "will be expanded in a few days", so the
2026 page (https://sv-comp.sosy-lab.org/2026/rules.php) is the one in force:

- Section "Witnesses": for C.unreach-call in all base categories but Arrays,
  Floats, Heap (no correctness witnesses) and Concurrency, Huawei (2.1, demo
  mode), a TRUE answer needs a correctness witness in format 2.0 or 2.1
  (1.0 for inactive tools only), written to `witness.yml`. The same holds for
  C.no-overflow. "The verification result is counted as correct only if at
  least one validator successfully validates the corresponding witness
  (except for the cases where witnesses are not required)." A correctness
  witness validator gets 300 s, 2 cores and 7 GB.
- Section "Evaluation by Scores and Runtime": TRUE correct is +2 and means a
  "correctness witness was confirmed"; TRUE incorrect is -32. The table has
  no row for an unconfirmed TRUE: it is not counted as correct, so it earns
  nothing.
- The 2.1 features function contracts and the `inductive` label are not
  supported in the competition (footnote * of the same table).

The format, from the user guide the rules link
(https://gitlab.com/sosy-lab/benchmarking/sv-witnesses/-/blob/main/user-guide/Witness-Format.md,
commit ce2a3d81 of 2026-12-03) and the schema
(format/schemas/correctness-witness-schema.yml there):

- "Content of Correctness Witnesses": a witness has at least one entry; an
  `invariant_set` entry's content is an array of invariants and contracts,
  "both are optional" ("Invariant Set"). An entry with `content: []` is
  valid.
- "Witness Validity": the format defines validity only; "Validity does not
  claim whether the witness is useful / trivial". So an invariant-free
  witness is accepted, and leaves the whole proof to the validator.
- "Evaluation Points of Invariants": a `loop_invariant` points at the first
  character of `for`, `while` or `do` and is evaluated before each
  evaluation of the controlling expression. "Inductive Invariant
  Evaluation": only invariants labelled `inductive` must be 1-inductive; an
  unlabelled one must just hold on every execution.

## What changed

The driver no longer refuses `--witness` with `--k-induction`. Under
`--property unreach-call`, every TRUE answer (complete unwinding, explicit
state search or k-induction) writes a format 2.0 `invariant_set` with the same
metadata as the violation witness and `content: []`. A TRUE without
unwinding assertions holds only up to the bound and gets no witness; other
properties get none either (Vereda's violation witnesses also cover
unreach-call only). The module facts the witness needs are now read right
after loading, so a TRUE found before the walk also has them.

## Validation

No validator was installed. CPAchecker 4.3, the current release, was
downloaded from cpachecker.sosy-lab.org and run as
`cpachecker --witnessValidation --witness witness.yml --spec
unreach-call.prp --32|--64 --timelimit 300s --heap 6000M`, Java 21; the
sv-witnesses linter (commit ce2a3d81) checked the schema. Tasks from the
sample of SV-COMP tasks main proves TRUE by `--k-induction --max-k-step 3`
(`~/tools/svcomp27-esbmc/vereda-kind-sample`), run through
`vereda.py --property-file unreach-call.prp --k-induction --max-k-step 3`:

| Tasks | Vereda | Linter | CPAchecker |
|---|---|---|---|
| locks/test_locks_5, 10, 13, 14-1, 15-2 | TRUE by k-induction | valid | confirmed |
| locks/test_locks_14-2, 15-1 | FALSE (base case) | valid | confirmed |
| loops/while_infinite_loop_1, trex02-1, for_infinite_loop_2; loop-lit/mine2017-ex4.10 | TRUE by k-induction | valid | confirmed |
| hardware-verification-bv/btor2c-lazyMod.h_Barrel | TRUE by k-induction | valid | confirmed |
| hardware-verification-bv/btor2c-lazyMod.Huffman_dec, h_b08 | TRUE by k-induction | valid | UNKNOWN in 300 s |
| loop-zilu/benchmark14_linear; eca-rers2012/Problem01_label40, Problem02_label23, Problem03_label38, Problem06_label57 | TRUE before any step | valid | confirmed |

All 19 witnesses pass the linter, and CPAchecker confirmed 17. The two it
could not confirm are hardware tasks whose proof it has to find again
without help. At SV-COMP those TRUE answers would score nothing unless
another validator proves them.

## Loop invariants: design, not built

An invariant-free witness makes the validator prove the task again in 300 s.
CPAchecker's correctness validation is k-induction with invariant generation
(config/correctness-witness-validation.properties), so it confirms what its
own k-induction proves and little else; invariants are what the rules
reward, through the validators.

What can be written soundly. The k-inductive property itself cannot: "no
reach_error within k iterations" is not a C expression over the state, and
a k-inductive property need not be 1-inductive. Any expression that holds
at the loop header on every execution can be written as an unlabelled
`loop_invariant`; only the `inductive` label, which SV-COMP does not use,
would need 1-inductiveness. A candidate I at the header of the loop is such
an invariant when the base case shows it at the first k header visits and
the inductive step, with I added to the hypotheses of the k assumed
iterations, shows it at the next one: that is k-induction on I, as for the
property. So the plan is to take candidates (intervals and congruences from
the interval analysis under #35, SCEV recurrences as `x == start + step * i`
only when i is a source variable, the loop's exit conditions), add each as a
check at the header in both walks, keep those that hold, and write them.
They also strengthen the step, which is #35's purpose.

Mapping to source. Vereda's IR keeps the header's values in phis. A phi
maps to a source variable through the `#dbg_value` record that names it in
the header (the record's DILocalVariable gives name, scope and type); a
variable still in memory maps through `#dbg_declare` on its alloca, and the
invariant reads it by name. A variable may be written only if its scope
covers the loop statement and no inner declaration shadows it; globals by
name. The location is the loop keyword, which the violation witness's
branching waypoints already find from the loop's debug location (`keyword`
in witness.cpp). Values are printed in the variable's C type (unsigned
constants with `u`, no expression that may overflow), since an invariant
with undefined behaviour is invalid.

Nothing of this is small: candidates come from #35, and each needs a check
in both walks. It stays under #37.

Follow-up issues: #1087 (k-inductive loop invariants in correctness
witnesses), #1088 (no-overflow witnesses), #1089 (measure how many TRUE answers
an invariant-free witness gets confirmed)
