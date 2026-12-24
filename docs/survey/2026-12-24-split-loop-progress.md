# Progress when another branch can stall the next base query

## Exploration policy

Each visit makes one decision about extending past the current bound.
The already scheduled finite window remains free. A known trip count
can consume the shared prefix when all remaining visits fit. Otherwise
the usual growth and storage allowances apply. A guard that folds to
the entry guard without new claims can still use the ordinary prefix,
even when earlier work exhausted the growth allowance.

On a competing path, a closed loop can reach an error in its body.
A loop with a symbolic exit can do the same. Extending either before
the next base query can expose the violation before the solver gets
stuck on a different branch. Such visits must have both prefix and
growth resources, no new symbols and no nested cut. They preserve
the ordinary checks, unwinding obligation and checkpoint. Explicit
loop limits and the induction hypothesis remain unchanged.

Record competition once, before the first iteration can add the
loop’s own exits. A prior cut already needs a deeper walk. For pending
arrivals in this frame or a suspended caller, first exclude the local
continuation. Then look for cycles through the other blocks and direct
calls. Missing an alternative simply leaves ordinary scheduling in place.

Counting every pending block advanced incremental_folded_loop_call
to k=1 even though the only alternative led to the shared return.
Counting any independent branch or call passed that regression but
made gcd_1+newton_2_5 go from a 1.53 s proof to a 20 s timeout. The
other branch computes a straight-line Newton approximation, so no
later bound can extend it. The gcd walk built 256 floating-point box
inputs instead of four for the branching solver. The final policy
requires competing work that can itself need a deeper bound.

## Comparison

Release builds with LLVM 23.1.6 and SV-Benchmarks eb5dbd4c217.
Compare main 1b0b0e1d3, the first proposal f0caaed90 and this revision
based on 1b0b0e1d3. Use vereda-wrapper.py --incremental-bmc --k-induction
-m32 -p properties/unreach-call.prp with individual witnesses, six
workers, a 20 s wall limit including compilation and a 3,200 MiB
address-space limit. These limits apply only to measurements.

Select combinations/pals_lcr.N.1.ufo.UNBOUNDED.pals+Problem12_labelLL.c
for N=3 with labels 02 and 05, then N=4 through 8 with labels 01, 02,
04, 05 and 09. All 27 had timed out on nightly 51510907550.

Main timed out on all 27. Both proposals reached the error at k=1
on all 22 tasks with N through 7. The first took 4.49–10.77 s
(median 8.08 s) and the revision 2.89–18.68 s (median 8.91 s).
These single runs on a shared host measure coverage, with no claim
of improved timing over the first proposal. All five N=8 cases
still timed out. For each proposal, native 32-bit replay consumed
the witness inputs at matching call sites and reached reach_error
at the indicated line on all 22 cases. Unspecified inputs used zero.

gcd_1+newton_2_5 proved in 1.53, 2.24 and 1.68 s respectively.
The four other controls timed out on all builds.

* pals_lcr.3_overflow.ufo.UNBOUNDED.pals+Problem12_label02
* Problem05_label40+token_ring.08.cil-1
* pc_sfifo_1.cil-2+token_ring.01.cil-1
* square_7+soft_float_5a.c.cil

## Controls at both widths

The incremental_split_loop and incremental_alternative tests use
-m32 and -m64. The closed loop moved from k=7 to k=1 on both
proposals. The symbolic exit with another pending loop moved from
k=8 on both earlier builds to k=1 here. Both of its new witnesses
replayed natively. The single-loop and acyclic alternatives kept
k=8. Disabled alternatives and fresh inputs kept k=7. A three-step
cut still gave UNKNOWN, as did --unwind 12 --unwindsetname run:0:3.
With the default check selection the closed loop moved from k=7 on
both earlier builds to k=1 here.

Follow-up issues: none.
