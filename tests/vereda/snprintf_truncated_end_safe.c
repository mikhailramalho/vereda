// RUN: -m32 --unwind 4
// RUN: -m64 --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The text ends before, at and past the end of the buffer. A cut text puts
// its terminator in the last byte the size allows and nothing after it.
#include <stdio.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int main(void) {
  char buf[8] = "abcdefg";
  int w = __VERIFIER_nondet_int(), n = __VERIFIER_nondet_int();
  if (w < 5 || w > 9 || n < 6 || n > 8)
    return 0;
  int r = snprintf(buf, n, "%c%-*d", 'x', w, 42);
  __VERIFIER_assert(r == w + 1 && buf[0] == 'x' && buf[1] == '4' && buf[2] == '2');
  __VERIFIER_assert(buf[r < n ? r : n - 1] == 0);
  __VERIFIER_assert(buf[r < n ? r - 1 : n - 2] == ' ');
  __VERIFIER_assert(n != 6 || buf[6] == 'g');
}
