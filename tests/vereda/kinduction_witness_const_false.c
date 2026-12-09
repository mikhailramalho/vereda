// RUN: --k-induction --max-k-step 3 --invariant-witness %S/kinduction_witness_const_false.yml
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Skipped witness invariant: marker declaration has attributes or a definition
// Derived from SV-Benchmarks loop-invariants, Apache-2.0.
// SPDX-FileCopyrightText: 2019 Dirk Beyer and Matthias Dangl
// SPDX-License-Identifier: Apache-2.0
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_loop_invariant(_Bool) __asm__("__VERIFIER_assume");
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned s = 0;
  while (__VERIFIER_nondet_uint()) {
    if (s != 0) ++s;
    if (__VERIFIER_nondet_uint()) __VERIFIER_assert(s == 1);
  }
  return 0;
}
