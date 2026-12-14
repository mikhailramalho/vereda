// From #1160
// RUN: --k-induction --max-k-step 3 --invariant-witness %S/kinduction_witness_eq1_false.yml
// EXPECT: ^VERIFICATION FAILED$
// Derived from SV-Benchmarks loop-invariants, Apache-2.0.
// SPDX-FileCopyrightText: 2019 Dirk Beyer and Matthias Dangl
// SPDX-License-Identifier: Apache-2.0
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned w = __VERIFIER_nondet_uint(), x = w;
  unsigned y = __VERIFIER_nondet_uint(), z = y;
  while (__VERIFIER_nondet_uint()) {
    if (__VERIFIER_nondet_uint()) { ++w; }
    else { --y; --z; }
  }
  __VERIFIER_assert(w == x && y == z);
  return 0;
}
