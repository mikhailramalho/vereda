// RUN: -m32 --property unreach-call --max-k-step 1
// RUN: -m64 --property unreach-call --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
unsigned a[500], b[500], c[500];
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 500)
    return 0;
  for (unsigned i = 0; i < n; ++i) {
    a[i] = i;
    b[i] = i + 2;
    if (i % 2)
      c[i] = i;
  }
  for (unsigned i = 0; i < n; ++i) {
    unsigned old = a[i];
    a[i] = b[i];
    b[i] = old;
  }
  for (unsigned i = 0; i < n; ++i)
    if (a[i] != i + 2 || b[i] != i || c[i] != (i % 2 ? i : 0))
      reach_error();
}
