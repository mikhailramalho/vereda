// RUN: -m32 --k-induction --max-k-step 8 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 8 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern void __VERIFIER_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
unsigned value;
void inner(unsigned n) {
  for (unsigned j = 0; j < n; ++j)
    for (unsigned h = 0; h < n; h += __VERIFIER_nondet_uint() ? 1 : 2) {
      value += 2;
      if (h == 3) __VERIFIER_error();
    }
}
int main(void) {
  unsigned outer = 0;
  while (__VERIFIER_nondet_uint() && outer < 5) {
    for (unsigned j = 0; j < outer; j += __VERIFIER_nondet_uint() ? 1 : 2)
      value += 2;
    inner(outer);
    if (value % 2 != 0) __VERIFIER_error();
    outer = (outer + __VERIFIER_nondet_uint()) % 5;
  }
}
