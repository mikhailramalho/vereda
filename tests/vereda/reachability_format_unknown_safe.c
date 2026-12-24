// An unknown conversion writes its buffer, never a private scalar.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT: exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
#include <stdio.h>
static int s;
static void check(void) {
  if (s)
    reach_error();
}
int main(void) {
  char b[16];
  while (1) {
    sprintf(b, "%Q");
    check();
    s = 0;
  }
}