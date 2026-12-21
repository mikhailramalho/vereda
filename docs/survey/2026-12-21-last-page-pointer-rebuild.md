# Last-page reservation for rebuilt pointers

The pointer form of #2302 bypassed the integer arithmetic safeguard: the forward
use walk deliberately stops at inttoptr, while rebuiltAddress accepted a pointer
integer with any constant offset. Neither path asked for last-page reservation.
A global could therefore be placed near the address-space endpoint and a rebuilt
pointer could become null, producing a spurious reach_error counterexample.

rebuiltAddress now also reports whether traversal crosses a nonzero constant add
or subtract. Both instruction and ConstantExpr inttoptr consumers propagate this
to observationFacts.lastPage. This retains the existing distinction between a
rebuilt pointer and an arbitrary integer address; no extra indirect-address
layout is required. Low-bit and/or/xor masks alone do not set the flag: they
preserve the page. Zero offsets also leave reservation unchanged.

The traversal follows both select arms and all phi inputs, including cyclic
phis through its visited set. An unsupported arm already takes the conservative
dynamic-address path, which reserves the last page. Sums of two ptrtoints have no
constant operand and likewise already take that path. Constant expressions in
global initializers are walked recursively and now consume the same offset
flag. This closes the same omission at both inttoptr entry points.

The two reported probes are separate C regressions, each at 32 and 64 bits and
with 32-bit k-induction. An additional C test preserves global initializer and
merged-value behavior; it already passed before the change. All three new C
files exit zero with AddressSanitizer and UBSan.

Median of three wall times on 64-bit runs with the tests' default flags, against
main at 56529b48c: 32_floppy 139.1 s with the fix and 140.1 s on main;
27_exStbFb 3.92 s with the fix and 4.03 s on main. The full vereda suite passes
(9,180 tests) and all 22 guard mutations are caught.

Follow-up issues: none
