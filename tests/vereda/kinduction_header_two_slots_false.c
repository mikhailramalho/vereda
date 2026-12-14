// RUN: -m32 --k-induction --max-k-step 5 --property unreach-call
// RUN: -m64 --k-induction --max-k-step 5 --property unreach-call
// EXPECT: ^FALSE_REACH$
// The two slots start equal and can take the same new value. They need
// independent choices for the state between the two assignments.
extern void reach_error(void);
unsigned a, b, *p = &a, *q = &a;
int main(void) {
  for (unsigned i = 0;; ++i) {
    if (i == 3 && p != q) reach_error();
    if (i == 1) p = &b;
    if (i == 4) q = &b;
  }
}
