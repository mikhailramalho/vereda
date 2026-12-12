// RUN: --ub-uninit-check
// RUN: --ub-uninit-check -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A %s with a precision reads at most that many bytes, which need no zero
// and are the only ones that need initialisation (#1488).
#include <stdio.h>
int main(void) {
  char s[2];
  printf("%.0s", s);
  s[0] = '#';
  printf("%.1s", s);
  return 0;
}
