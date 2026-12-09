// RUN: --k-induction --max-k-step 3 --invariant-witness %S/kinduction_witness_call.yml
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// EXPECT: Skipped witness invariant: unsupported or side-effecting expression: CallExpr
// Derived from SV-Benchmarks loop-invariants, Apache-2.0.
// SPDX-FileCopyrightText: 2019 Dirk Beyer and Matthias Dangl
// SPDX-License-Identifier: Apache-2.0
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned s = 0;
  while (__VERIFIER_nondet_uint()) {
    s = 1;
    __VERIFIER_assert(s == 1);
  }
  return 0;
}
