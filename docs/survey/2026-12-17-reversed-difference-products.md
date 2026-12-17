# Share products across reversed differences (#1984)

On 47e6c214d, the first base query for
`hardness/hardness_codemodifications_functionizing_file-86.i` compares one
value against both `(x - y) * z` and `-(z * (y - x))`. The second guard
checks a conditional assignment made under the first. Proving the guards
equivalent from separate multipliers requires nonlinear reasoning.

In a fixed-width bitvector ring the products before the outer negation
are additive inverses, including when negation wraps. When building a
nonconstant product, look up the reversed difference and its product
with the same factor in either order. If both exist, negate that product.
This keeps the first product intact and avoids constructing speculative
terms. The existing double-negation fold then makes the guards identical.

I used a Release build with LLVM 23.1.6 and Bitwuzla 0.11.1 and ran
`vereda.py` with `-m32 --property unreach-call --incremental-bmc --k-induction`
under a 60 s timeout. Main finished the first base case in 0.021 s,
reported an inconclusive first step and timed out solving the second
base case. Sharing reduced the first base dump from two `bvmul` occurrences
to one. The division abstraction proved the first inductive step and
the verifier reported success in 0.067 s total with 48 MB peak memory.

Follow-up issues: none
