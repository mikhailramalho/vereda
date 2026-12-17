// RUN: -m32 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  volatile unsigned untouched = 7;
  int value = 0, count = 0;
  while (__VERIFIER_nondet_uint()) {
    scanf("%d", &value);
    printf("%d%n", value, &count);
    if (count == 2 && untouched != 7) reach_error();
  }
}
