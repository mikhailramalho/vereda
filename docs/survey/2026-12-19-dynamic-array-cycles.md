# Repeated states with runtime-sized stack arrays

The two remaining array examples in the #2253 survey have witnesses
with exactly two cells. Their initialization loops write both cells.
The next loop reads them in turn and returns to the same index.

On the private checked copy, restrict a byte allocation to twice the
cell size. Accept only a single allocation per activation, a private
pointer spill and simple, aligned accesses of one integer type. Cut the
path if an index exceeds one or if a read precedes the first write to
that cell. Replace each cell with a scalar and a written bit. Promotion
makes these part of the ordinary repeated-state check. No array bound
or initialization assumption reaches the termination proof.

Allow up to four iterations for this restricted probe, subject to the
requested bound. With the previous cap of two, both examples still gave
UNKNOWN. Both first gave a repeated state at bound three.

## LP64 SV-Benchmarks results

Release LLVM 23.1.6 and Bitwuzla, one run with
`--property termination --max-k-step 32`. The earlier times come from
[the input cycle survey](2026-12-19-checked-input-cycles.md).
Times are verifier-reported seconds.

| termination-15 task | Earlier result | Checked result | Length |
| --- | --- | --- | ---: |
| array14_alloca | UNKNOWN in 4.016 s | FALSE_TERMINATION in 0.048 s | 2 |
| array15_alloca | UNKNOWN in 5.705 s | FALSE_TERMINATION in 0.024 s | 2 |

Other lengths, escaping pointers and mixed cell types remain outside
this restricted search. These two examples do not measure coverage
of the full benchmark families.

Follow-up issues: #2246
