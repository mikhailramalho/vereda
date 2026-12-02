# Rewriting division by a constant before the solver

Recorded 2026-12-01. Not adopted.

## The question

Several verifiers rewrite a division by a constant before the solver sees
it: by a power of two into a shift, otherwise into a multiplication by a
reciprocal ("magic number", as compilers and KLEE's STP builder do). Vereda
leaves `bvudiv`/`bvsdiv` by a constant to Bitwuzla, except that InstCombine,
in ir's pipeline, already turns an unsigned division or remainder by a
power of two into `lshr` or `and`. A signed division by a power of two stays
`sdiv`, since an arithmetic shift rounds toward minus infinity where C
truncates.

The gmtime model of #697 raised it again: `time_h_gmtime_ranges` and
`time_h_gmtime_r_ranges` pass a fully nondet 64-bit time through about
twenty chained divisions and remainders by constants (Hinnant's
civil-from-days algorithm) and do not finish within the suite's 300 s.

## What was tried

Two rewrites, against main at ca0e24d0:

- In the term builder, a division or remainder by a constant c above 1, of a
  symbolic x, became a fresh quotient q and remainder r pinned by
  `x = q * c + r` (computed wide enough not to wrap), with `r` in `[0, c)`,
  or of x's sign and below c in magnitude for signed division. The pair is
  exact, and a constant x still folded as before.
- By hand in C, the reciprocal form a compiler emits for `x / 7`: the high
  half of `x * 0x24924925` (32-bit) or `x * 0x2492492492492493` (64-bit),
  then the add-and-shift correction.

The test program checks `q * 7 + r == x && r < 7` and that division by 7 is
monotonic, for two nondet values, so the solver must prove both hold for
every input.

## Measurements

One run each, all at once, each on its own physical core of an otherwise
idle socket (two Xeon E5-2698 v4, 2.2 GHz), 900 s limit:

| program | `bvudiv` (main) | pinned q and r | reciprocal multiply |
| --- | ---: | ---: | ---: |
| `x / 7` properties, 32-bit | 1.41 s | 1.81 s | over 900 s |
| `x / 7` properties, 64-bit | 12.01 s | 18.42 s | over 900 s |
| `time_h_gmtime_ranges` (#697) | over 900 s | over 900 s | |
| `time_h_gmtime_r_ranges` (#697) | over 900 s | over 900 s | |

Bitwuzla's own divider circuit for a constant divisor is the cheapest of
the three. The pinned pair is 28% (32-bit) and 53% (64-bit) slower, and the
reciprocal form does not finish at all. Neither changes the gmtime tests:
what costs there is proving the ranges of the results through the whole
chain, not encoding each division. (Writing the quotient trick into the
model's C code, as the #697 batch tried, solved them in about a second but
made constant times take minutes, since the trick then also applies where
folding would have done the work.)

## Conclusion

Leave division by a constant to Bitwuzla. The power-of-two cases that pay
are already shifts through InstCombine.
