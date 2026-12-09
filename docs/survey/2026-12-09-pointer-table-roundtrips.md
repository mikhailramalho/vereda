# Bounded pointer-table round trips (#1220)

Measured on main at 95d7e6a2, with and without this change.

LLVM InstCombine already removes the equal-width pointer/integer round trips in
ESBMC's obj probe (#1220): the processed 32/8 IR has pointer loads and no ptrtoint or
inttoptr. Adding an encoder-only inverse would not improve this workload.
The encoder otherwise maps ptrtoint to base(object)+offset and inttoptr to an
exposed-object address search. A numeric-address inverse cache would need care
with lifetimes, reused addresses and distinct provenance; none was introduced.

The cost survives in table loads. Memory::load reconstructed individual pointers
for at most eight known choices, then fell back to symbolic byte/provenance reads
and subtraction of a symbolic object's base. The patch extends that existing fold
within its existing 1,024-byte lookup budget: up to 128 pointer entries at 64 bits
or 256 at 32 bits. It reconstructs entries before joining them. One-past pointers
keep their object and offset, null stays null, and integer-provenance entries still
use fromAddress. Unknown bytes and over-budget/unbounded domains retain fallback.

On the loaded development host, head solve seconds for N=16/32/64,C=8 were
0.521/2.033/9.575; N=32,C=16 was 10.829. All four verdicts were FAILED as expected.
Use these numbers only for growth: doubling N gives 3.90x and 4.71x; doubling C
at N=32 gives 5.33x. Base N=16/32/64,C=8 was 37.190/88.669/294.625 seconds (2.38x then 3.32x growth);
N=32,C=16 was 316.011 seconds (3.56x growth on doubling C).
There is still superlinear solve growth after pointer reconstruction is removed.

Six new C programs exercise tables, one-past/null pointers and integer-origin
conversion, with safe and failing cases and separate 32/64-bit verifier runs.
An existing unit test now checks structural pointer-choice preservation for
16/32/64/128-entry tables at both widths. All six native 64-bit ASan/UBSan runs
match their expected verdicts. Native 32-bit sanitizer runs were not possible
(no i386 sanitizer runtime in the LLVM 23 install).
The full Vereda suite finished with 3599 passed, 5 skipped and zero failures
(3604 scheduled). Closest imported groups finished with 27 passed / 2 skipped
and 18 passed / 6 skipped, zero failures (53 scheduled). All 12 new C verifier
runs passed. There were no timeouts.

The remaining solve growth is #1226; measure real workloads before changing the
1,024-byte lookup budget.

Follow-up issues: #1226.
