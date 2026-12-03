# Bitwuzla sensitivity to equivalent term sharing and reshaping

Date: 2026-12-02
Base: `origin/main` (`4edf157b`)
Solver: Bitwuzla 0.11.0 via camada 0.26.

## Observed cases

Three independent PRs produced bit-for-bit equivalent (or strictly smaller) SMT
formulas that slowed Bitwuzla by 1.5x to 2.3x on a single regression benchmark
each:

| PR | Rewrite / structural change | Benchmark | Solve time / memory change |
| --- | --- | --- | --- |
| #703 (early) | `b + (a - b) -> a` (2 fewer `bvadd`s, 9,799 -> 9,795 defs) | `esbmc-unix2/27_exStbFb` (k=8) | 81.5 -> 167.7 s (2.0x), 1,037 -> 2,282 MB (2.2x) |
| #728 | Memory array rearrangement | `esbmc-unix2/27_exStbFb` | ~1.5x solve slowdown |
| #727 (initial) | `c2 - (y + c1) -> (c2 - c1) - y` on ~70 byte-position subtractions sharing `x + 2` | `esbmc/32_floppy` (k=1) | CI: 24.8 -> 82.3 s (2.3x wall), 1,505 -> 2,225 MB; box: 30 -> 65 s, 1.5 -> 2.2 GB |

## Mechanism in #727

In `esbmc/32_floppy`, a pointer offset `x + 2` is built once and shared across
about 70 constant subtractions (`0 - (x + 2)`, `1 - (x + 2)`, ...,
`63 - (x + 2)`) from the memory model comparing 64 byte positions against the
pointer. Rewriting `c2 - (y + c1)` into `(c2 - c1) - y` dropped all but one
use of the shared `x + 2` definition (4,469 -> 4,468 defs) and replaced each
subtraction with a distinct constant minus `x`. Although the rewritten formula
is no larger and mathematically identical, Bitwuzla's bound-1 solve more than
doubled in time and grew by ~720 MB.

## Design rule

Term-builder rewrites that do not strictly reduce DAG size or unlock a
downstream fold (such as trailing-zero alignment or summand cancellation) can
regress Bitwuzla when they break sharing of a multi-use subterm. For #726/#727,
keeping only the cancelling rule `c - (c - y) -> y` returns an existing term
verbatim without reshaping or breaking sharing of `y +/- c1`.

Follow-up issues: #726 (narrowed to `c - (c - y) -> y` in #727).
