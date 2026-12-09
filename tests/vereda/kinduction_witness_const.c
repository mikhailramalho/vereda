// RUN: --k-induction --max-k-step 3 --invariant-witness %S/kinduction_witness_const.yml
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// EXPECT: Loop invariant candidate Boolean
// Derived from SV-Benchmarks loop-invariants, Apache-2.0.
// SPDX-FileCopyrightText: 2019 Dirk Beyer and Matthias Dangl
// SPDX-License-Identifier: Apache-2.0
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned s = 0;
  while (__VERIFIER_nondet_uint()) {
    if (s != 0) ++s;
    if (__VERIFIER_nondet_uint()) __VERIFIER_assert(s == 0);
  }
  return 0;
}
