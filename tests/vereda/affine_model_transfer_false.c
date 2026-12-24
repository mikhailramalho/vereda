// A transfer that duplicates a token invalidates the proposed sum.
// RUN: -m32 --incremental-bmc --k-induction --max-k-step 6 --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 6 --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  _Bool a = 0, b = 0, c = 1;
  for (;;) {
    if (a && b)
      reach_error();
    unsigned n = __VERIFIER_nondet_uint();
    _Bool x = a && (n & 1);
    _Bool y = b && (n & 2);
    _Bool z = c && (n & 4);
    a = (a && !x) || z;
    b = (b && !y) || x;
    c = c || y;
  }
}
