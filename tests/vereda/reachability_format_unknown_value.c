// What an unknown conversion leaves in its buffer is any value.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT-NOT: error calls$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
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
    s = b[0] == 'x';
    check();
    s = 0;
  }
}