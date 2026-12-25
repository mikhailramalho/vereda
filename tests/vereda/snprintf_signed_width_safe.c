// RUN: -m32 --unwind 4
// RUN: -m64 --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A width or precision of either sign bounds the text by its magnitude, so
// the walk does not visit the whole buffer.
#include <stdio.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
char buf[32768];
int main(void) {
  int w = __VERIFIER_nondet_int();
  if (w < -9 || w > 9)
    return 0;
  int r = snprintf(buf, sizeof buf, "%*d%.*d", w, 5, w, 7);
  int m = w < 0 ? -w : w;
  __VERIFIER_assert(r == (m > 1 ? m : 1) + (w > 1 ? w : 1));
  __VERIFIER_assert(buf[r - 1] == '7' && buf[r] == 0 && buf[18] == 0);
  __VERIFIER_assert(w != -9 || (buf[0] == '5' && buf[8] == ' ' && buf[9] == '7'));
}
