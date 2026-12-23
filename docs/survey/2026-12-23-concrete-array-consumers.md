# Concrete consumers of independent array outputs

The prior multi-output implementation (aed629220) changed the term
representation in two programs. Both finite scan runs and the ADPCM
test were still solving at the local diagnostic cutoff of 60 seconds.
For the finite scan a single representative fill produced two fresh input
arrays instead of 4096 scalar inputs. The early return in the following
loop requires explicit visits, so a concrete equality at each index now
needs array reasoning. Keep the scalar path for fixed-size independent
inputs feeding an explicit scan. Symbolic counts, correlated outputs and
filtered inputs retain the joint summary.

In ADPCM the reset loops assign zero to multiple arrays. Indexed lambdas
survived the concrete decoder updates and left the solver a symbolic
overflow query. Use the existing byte fill when a flat output is written
unconditionally with zero in contiguous full-width elements over a known
span. Guarded, strided or partial-width writes retain the lambda.
ADPCM now summarises all six loops with no remaining solver checks.

Five alternating release pairs on e4bc16606 versus this branch gave
these median wall times and reported peak memory. All verdicts were
SUCCESSFUL. The standalone regression selection passed all 84 checks.

| Task | Main seconds | Branch seconds | Main MB | Branch MB |
|---|---:|---:|---:|---:|
| overflow_12_adpcm | 0.337 | 0.330 | 83 | 72 |
| kinduction_finite_scan 32 | 0.350 | 0.360 | 71 | 69 |
| kinduction_finite_scan 64 | 0.361 | 0.367 | 71 | 70 |

The local integration with filtered writes (f56d94feb) passed 87 controls
and proved revcpyswp2 and both array_init_pair_symmetr variants at bound
one. The standalone tests include a zero fill with untouched endpoints
and a conditional hole in the third array.

Follow-up issues: none
