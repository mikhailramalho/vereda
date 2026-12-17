// RUN: --property unreach-call --k-induction
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>

extern void reach_error(void);
int count;

int main(void) {
  char buf[16];
  sprintf(buf, "ab%n", &count);
  if (count)
    reach_error();
}
