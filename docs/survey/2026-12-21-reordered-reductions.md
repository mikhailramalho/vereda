# Compare reordered reductions before bit-blasting

In the Dec 21 k-induction run [50742727598](https://github.com/mikhailramalho/vereda/actions/runs/50742727598), the last progress message for 332 out-of-memory tasks was solving. The fixed-size `array-crafted` tasks include sums, averages and XOR reductions after a swap and a rotation. Even for the same symbolic array cells, different accumulation orders gave the solver separate chains to bit-blast. On `mapsum4` the final walk took about 29 s on both builds. Main sent four checks to the solver. Folding the equality left three and the solving time rounded to zero.

The fold checks the multiplicity of each symbolic addend or the parity of each XOR operand. Constants accumulate at the original bit width. Matching outer bit slices and divisions by the same term preserve equality of the full operands. No operation moves through a division. Any mismatch leaves the ordinary equality path in place.

Walking both trees at every comparison of growing prefixes could take quadratic work. The visit count across comparisons is bounded by four times the term arena's node count. This covers a pair of full binary trees including leaves for a single comparison. A shared subtree can spend the allowance sooner, in which case the comparison falls back to the solver.

## Paired runs

Release binaries from `2d7392d81` and this change, LLVM 23.1.6, Bitwuzla 0.11.1. One run per input and binary on a shared host, CPUs 10–19. I used `vereda-wrapper.py --incremental-bmc --k-induction --arch 32` with `unreach-call.prp`, a 65 s external wall limit and a 6,000 MB address-space limit. The times include the wrapper, compiler and verifier. RSS is the peak reported by GNU time. Each task expects TRUE.

| Task | Main | Wall s | RSS MiB | Change | Wall s | RSS MiB |
|---|---|---:|---:|---|---:|---:|
| mapavg1 | timeout | 65.09 | 285 | TRUE | 0.30 | 48 |
| mapavg2 | timeout | 65.08 | 1814 | TRUE | 1.80 | 81 |
| mapavg3 | OOM | 36.29 | 4994 | TRUE | 5.28 | 145 |
| mapavg4 | timeout | 65.16 | 2121 | TRUE | 40.21 | 1034 |
| mapsum1 | timeout | 65.05 | 133 | TRUE | 0.31 | 48 |
| mapsum2 | timeout | 65.11 | 761 | TRUE | 0.70 | 54 |
| mapsum3 | OOM | 35.47 | 4945 | TRUE | 4.11 | 144 |
| mapsum4 | timeout | 65.21 | 2610 | TRUE | 38.20 | 1057 |
| xor1 | TRUE | 0.60 | 60 | TRUE | 0.30 | 49 |
| xor2 | TRUE | 3.20 | 204 | TRUE | 0.51 | 53 |
| xor3 | TRUE | 40.16 | 1285 | TRUE | 1.63 | 128 |
| xor4 | OOM | 36.24 | 4917 | TRUE | 8.41 | 798 |

For a negative control I summed two independent arrays of 1,024 nondeterministic unsigned integers and checked their sums for equality under `--unwind 1025 --property unreach-call`. Both binaries found the violation in all eight runs (main, change, change, main at each width). The 32-bit wall times were 2.06, 1.20, 1.20 and 1.10 s. The 64-bit times were 1.20, 1.20, 1.20 and 1.10 s. Peak RSS stayed within 269–270 MiB.

Follow-up issues: none
