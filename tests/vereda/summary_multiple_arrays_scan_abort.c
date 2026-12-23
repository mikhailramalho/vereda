// RUN: -m32 --property unreach-call --max-k-step 1
// RUN: -m64 --property unreach-call --max-k-step 1
// EXPECT: Summarised 3 array loop\(s\)
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The checking loop's abort is not a data-dependent exit, so the nondet
// arrays stay summarised instead of being unrolled.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
extern void abort(void);
int main(void) {
  int a[20000], b[20000], c[20000];
  for (int i = 0; i < 20000; ++i) {
    a[i] = __VERIFIER_nondet_int();
    b[i] = __VERIFIER_nondet_int();
  }
  for (int i = 0; i < 20000; ++i)
    c[i] = a[i];
  for (int i = 0; i < 20000; ++i)
    if (a[i] != c[i]) {
      reach_error();
      abort();
    }
}
