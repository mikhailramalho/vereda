// RUN: -m32 --k-induction --max-k-step 2 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 2 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Each sum below is used twice, so the tree under the last one has about
// 2^48 leaves. The path equalities interpret each sum once per path; walking
// the tree instead never finished. The proof needs only i - j == 0.
extern int __VERIFIER_nondet_int(void);
void reach_error(void) {}
int main(void) {
  unsigned a = 1, b = 2, i = 0, j = 0;
  while (__VERIFIER_nondet_int()) {
    a += b;
    b += a;
    a += b;
    b += a;
    a += b;
    b += a;
    a += b;
    b += a;
    a += b;
    b += a;
    a += b;
    b += a;
    a += b;
    b += a;
    a += b;
    b += a;
    a += b;
    b += a;
    a += b;
    b += a;
    a += b;
    b += a;
    a += b;
    b += a;
    a += b;
    b += a;
    a += b;
    b += a;
    a += b;
    b += a;
    a += b;
    b += a;
    a += b;
    b += a;
    a += b;
    b += a;
    a += b;
    b += a;
    a += b;
    b += a;
    a += b;
    b += a;
    a += b;
    b += a;
    a += b;
    b += a;
    a += b;
    b += a;
    i++;
    j++;
  }
  if (i != j)
    reach_error();
  return a == b;
}
