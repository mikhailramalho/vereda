// RUN: -m32 --k-induction --max-k-step 6 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 6 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <stdio.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
static __attribute__((noinline)) void output(int *p) {
  printf("abc%n", p);
}
int main(void) {
  int first = 0, second = 0;
  for (unsigned i = 0; __VERIFIER_nondet_uint(); ++i) {
    if (i == 0) {
      output(&first);
      output(&second);
    }
    if (i == 3 && second == 3) reach_error();
  }
}
