# Quotient facts in the inductive step

Replaying the saved strengthened step from the overshoot trial at `41b61334`
gives UNSAT with exact division. Removing the exact equation gives SAT even
with `n = i = k = 0` and `q = 1`, where `q` stands for unsigned `n / 3`.
Both results reproduce with Z3. The December 9 unsigned-quotient change already
rules out this witness. On local main (`34221465`), fixing the same values in
the abstract dump gives UNSAT. The existing quotient facts still admit
`n = 3, q = 0` when queried on their own.

## Exact facts for a constant divisor

For a nonzero unsigned divisor `d` of width `w`, define `p = q*d` and
constrain the proposed quotient by three unsigned comparisons.

    q <= floor((2^w - 1) / d)
    p <= n
    n - p < d

The first comparison makes the product representable. The second makes the
subtraction representable. The last comparison therefore bounds the ordinary
integer remainder. Taking `r = n - p` gives `n = q*d + r` and `0 <= r < d`,
which characterize the quotient uniquely. Every exact quotient satisfies all
three comparisons. Subtraction also covers dividends near the maximum, where
adding `d` to `p` could wrap.

Signed division truncates toward zero. Divide the unsigned operand magnitudes
with the same constraints. Use the operand signs to select either the proposed
result or its modular negation as the quotient magnitude. This transformation
is its own inverse. The residual magnitude is less than `abs(d)`. Restoring
the dividend's sign to a nonzero residual gives the signed identity for every
representable quotient. Unsigned bits can hold the magnitude of the minimum
signed value. Minimum divided by minus one retains the SMT bit-vector overflow
result, for which the signed identity holds modulo the word width. Zero and
symbolic divisors keep their previous abstraction. A symbolic divisor would
introduce a product of two unknowns in the abstract step.

The step's permanent context retains the comparisons across solver renewal.
Each exact interpretation satisfies them, so an abstract UNSAT discharges the
exact check. The existing temporary exact retry still handles abstract SAT
before any induction decision. Only the reachable base case reports a program
violation.

## The original two loops

With ILP32, reachability and a bound of three, local main returns UNKNOWN.
At bound one its dumped retry is SAT even with exact division. One model has
`n = 0x4aefe`, `i = 0xe0cfa = 3*n` and `k = 0`. The real stride-three loop
exits with `n <= i <= n+2`. This model violates the upper bound. Quotient
facts alone cannot exclude it.

In a local trial the existing recurrence producer also proposed its checked
overshoot bound for an unsigned counter starting at zero. The strengthened
bound-one dump is UNSAT in Z3 both with and without the temporary division
and remainder equations. Removing the new residual bound as well still gives
UNSAT in 0.90 seconds. Main already has enough quotient precision for this
strengthened query. With the Z3 backend the verifier proves both loops
at bound one in 2.08 seconds. Its strengthened abstract solve takes 0.638
seconds. Bitwuzla spends the entire 60-second run in that strengthened
abstract solve. The trial candidate activation would introduce that cost on
the default path and was discarded.

A three-variable projection isolates the arithmetic cost. Bound unsigned
`n <= 20000001` and `k <= 6666667`, constrain `n <= i <= n+2` and
`3*k + i = 3*n`, then ask for `3*k + 3 <= n`. The latter follows if the
first loop exits with `k < n/3`. These small ranges preclude wrap. The
inequalities imply `3*n <= 2*n-1` for `n >= 3`; smaller dividends already
contradict `3*k+3 <= n`. This query contains only bit-vector additions,
constant products and comparisons. Z3 returns UNSAT in 0.36 seconds.
Bitwuzla exceeds 60 seconds even here.

At both widths the reduction checks the first loop's residual and the second
loop's remaining count. The baseline uses exact confirmation to prove it.
The new facts discharge the abstract step. The stricter unsigned twin fails.
The signed control passes through an abstract SAT and exact retry before the
base case reaches its error. The solver unit enumerates small dividends and
checks inequivalence to exact division, including high-bit unsigned divisors
and negative signed divisors.

The paired 60-second sample used the YAML data models and properties for
vnew1, fifteen nla-digbench tasks and five loops-crafted-1 controls. Both
builds reported fourteen violations and seven timeouts with identical task
outcomes. The original vnew1 timed out on both. Both CTest splits reported
zero failures across 5,148 configurations, including skips.

Follow-up issues: #1271 stays open for enabling the checked unsigned stride-three overshoot candidate once its strengthened step solves fast in the default solver; the Bitwuzla cost of the linear projection is being investigated separately.
