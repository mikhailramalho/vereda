# Heap reuse and fixed pointer differences

## Cause

The uthash test9 programs store a handle offset in hho. Clang lowers
the field address and the allocation address to two ptrtoint operations
and subtracts them. Before InstCombine, keepAddressCompares followed
both conversions through the subtraction to a store. That turned on
vereda.address-compares for the module. InstCombine then replaced the
stored difference with 8 on ILP32. No ptrtoint remained in BER test9-1.

The flag made Memory::allocate track reusable heap starts and
Memory::place separate potential reuses from live ranges. Rehashing
frees the previous buckets, so later allocations can reuse a start.
The insertion walk on 974183b88 already folded nearly all the program.
At bound 3 the BER cleanup walk had 1,010 objects and just two symbols.
Its base query still had to solve the layout of those objects.

I ran the 32-bit wrapper with --dump-smt-only, --unlimited-k-steps
and --k-step 2, inspecting formula-k3.smt2. With a low explicit finite
bound the walk stops before it unrolls the entire insertion loop.

| BER test9-1 cleanup, bound 3 | Main | Change |
| --- | ---: | ---: |
| Bytes in SMT script | 58,503,392 | 124 |
| Base address declarations | 1,004 | 0 |
| Assertions | 460,890 | 1 |
| Unsigned less-than operations | 924,788 | 0 |
| Sequential induction base walk | 5.126 s | 0.340 s |
| Peak memory through that walk | 873 MiB | 78 MiB |

The remaining assertion asks whether malloc succeeded. A 25 s perf
recording of plain BMC on main collected 2,377 user-cycle samples.
Bitwuzla node interning accounted for 11.38% and substitution of
embedded constraints for 5.60%. The original query timed out. On the
change the base query took 71 microseconds.

## Rule

Stop following a use for the address reuse flag only at subtraction
of two direct pointer conversions. Both pointers must have the same
SSA base after stripping fixed offsets. In a subtraction no wider than
the pointer index, the common base cancels modulo the result width.
This holds for wrapping offsets too. Wider conversions could expose
a wrap. Different roots, non-default address spaces and undef or
poison roots keep the conservative path. Every other use of either
conversion is still followed. No arithmetic, check, allocation or
bound is rewritten.

## Results

I used release builds with LLVM 23.1.6, Camada 0.27 and Bitwuzla
0.11.1, the SV-COMP wrapper at --arch 32, VEREDA_TRACE_QUERIES=1,
two CPUs per task, a 6 GiB address-space cap and a 60 s wall limit.
All five deterministic test9 rows in the ten-task uthash sample
timed out at bound 3 on main in plain BMC.

| Sample case | Changed plain BMC | Verdict | Changed sequential k-induction |
| --- | ---: | --- | ---: |
| BER test9-1 cleanup | 0.80 s | FALSE_MEMCLEANUP | timeout |
| OAT test9-1 cleanup | 0.90 s | FALSE_MEMCLEANUP | timeout |
| OAT test9-2 cleanup | 1.00 s | TRUE | timeout |
| BER test9-1 termination | 0.90 s | TRUE | 0.90 s |
| OAT test9-2 termination | 1.10 s | TRUE | 1.10 s |

Across all 24 missed test9 termination and cleanup rows plain BMC
produced 24 correct verdicts and zero wrong ones. All 12 termination
cases returned TRUE in 0.90–1.10 s. The 12 cleanup cases took
0.80–1.00 s, six TRUE and six FALSE_MEMCLEANUP. The wrapper reports
that it cannot emit a violation witness without a reach_error target
for those cleanup failures. The counts measure verifier verdicts.

On the ten-task sample the changed plain BMC run gave five correct
answers, five timeouts and zero wrong answers.

On the ten-task sample, sequential k-induction went from zero to
two correct answers with no wrong answers. The remaining three
cleanup cases progressed to the inductive step at k=3, where a
historical allocation identity query exhausted the minute. The
four nondeterministic no-overflow cases timed out. SFH test7-1
memsafety lost the address flag but still spent the minute solving
repeated forgotten-memory queries. It reached bound 199 versus 181
on main. These are separate costs.

The focused regression run passed 357 tests. Both existing KNOWNBUG
variants of layout_onepast_deref_loaded_fail skipped. The new cases
check a stored field difference at both widths, a second use of the
same conversion that exposes heap reuse, and a wider subtraction.
The stored field test set the flag on main at both widths.

The full 516-task comparison requested in #1676 is outside this
uthash sample. This change covers fixed offsets only.

Follow-up issues: #1676
