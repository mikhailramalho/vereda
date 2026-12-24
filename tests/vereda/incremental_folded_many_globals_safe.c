// RUN: --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 384
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The addresses of the 1,100 globals are symbols that exist before the loop
// runs. They must not use up the allowance that lets a constant loop finish.
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
#define G10(n) int n##0, n##1, n##2, n##3, n##4, n##5, n##6, n##7, n##8, n##9;
#define G100(n) G10(n##0) G10(n##1) G10(n##2) G10(n##3) G10(n##4) \
  G10(n##5) G10(n##6) G10(n##7) G10(n##8) G10(n##9)
#define P10(n) &n##0, &n##1, &n##2, &n##3, &n##4, &n##5, &n##6, &n##7, &n##8, &n##9,
#define P100(n) P10(n##0) P10(n##1) P10(n##2) P10(n##3) P10(n##4) \
  P10(n##5) P10(n##6) P10(n##7) P10(n##8) P10(n##9)
#define ALL(X) X(a) X(b) X(c) X(d) X(e) X(f) X(g) X(h) X(i) X(j) X(k)
ALL(G100)
int main(void) {
  unsigned x = 1;
  for (unsigned n = 0; n < 2000; ++n)
    x = (x * 33 + n) % 65521;
  if (x != 2794)
    reach_error();
  int *all[] = {ALL(P100)};
  *all[__VERIFIER_nondet_uint() % 1100] = 1;
  return 0;
}
