# Values of an address index

The enumeration of the global pointer slots a load may read, and of the
offsets a GEP may add in the points-to graph, listed the values of an index
from the form of its instruction: a mask, remainder or right shift by a
constant, a narrow type, a select, or an addition, subtraction or
multiplication with one constant operand. Any other instruction made the
address unknown.

It now evaluates the index expression over sets. Each integer value has a
range and, while they fit the existing limit, a list of its values. Any
integer binary operation, extension or truncation is applied to every pair of
listed operands and to their ranges, with LLVM's ConstantRange. A select or a
phi is the union of its inputs. Everything else is unrestricted.

## Soundness

Every step maps a superset of the operands' values to a superset of the
results. Flags, attributes and metadata are not read. An operation that LLVM
leaves without a value for some of the operands (a shift by the width or
more, a division by zero, a signed division that overflows) has an
unrestricted result. The phis of a cycle are unrestricted while the rest of
the cycle is evaluated, which covers every round. Each phi is then evaluated
once from those results. A second version started a cycle at the value asked
for first, so its answers depended on the order of the questions and one lost
a proof.

On 8000 random functions the values met in runs were all listed, a list was
the same alone or after others in any order, and none was longer than the old
code's.

The old limit of 64 visits per index is gone. A first version kept it, and a
long expression h then used it up before the 5 of h % 5 was read, which lost
proofs the old code had. Each value is evaluated once per scan, however many
addresses use it, and a worklist replaces recursion, so the work ends without
a limit. The limits on the length of a list are unchanged.

## Measured

A loop writes through table[i], where only the last slot reaches the array it
checks. Each row is an expression for i that stays below that slot, under
k-induction with 60 s of CPU time.

| i | before | after |
|---|---|---|
| x % 65 | proved, 0.1 s | proved, 0.1 s |
| x % 33 + y % 32 | no answer | proved, 0.1 s |
| (x & 31) \| ((y & 1) << 5) | unknown, 48 s | proved, 0.1 s |
| (x % 35) ^ 1 | no answer | proved, 0.1 s |
| x % 640 / 10 | no answer | proved, 0.1 s |
| (x % 5) * (y % 17) | no answer | proved, 0.2 s |
| 0, or x % 65 on one branch | no answer | proved, 0.1 s |

Of 2710 sv-benchmarks tasks run for 5 s each, 91 list a varying index. In 55
of them the new code lists one the old code could not, most often a phi of
two constants. This scan and the next comparison ran the first version, with
the visit limit. No task in the scan listed fewer values, but the scan holds
no index as long as the ones that limit lost. On 40 of the 91, with
60 s of CPU time each, no verdict changes: three FALSE, two UNKNOWN and 35
without an answer on both sides. The five that end take 18.5 s before and
18.6 s after in total.

Run times on long expressions, without the visit limit (user CPU time, all
proved on both sides):

| program | before | after |
|---|---|---|
| 4000 operations, one address | 0.26 s | 0.27 s |
| 100000 operations, one address | 5.1 s | 5.6 s |
| 4000 operations, 1000 addresses along them | 0.50 s | 0.51 s |
| 6000 operations on bytes, one address | 2.9 s | 2.9 s |

## Not adopted

LLVM's computeKnownBits would have replaced the ranges in fewer lines. It
takes a shift amount to be below the width even when told to ignore flags:
for 5 << n it excludes zero, which the solver's shift does give.

The written-prefix candidate requires one header phi. Taking the phi that
indexes the store instead proves loops with an extra register that main
leaves unknown, but of 1255 array and loop tasks only nine reach it, and at
60 s none of them changes verdict.

Follow-up issues: none
