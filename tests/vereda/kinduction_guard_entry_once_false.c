// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The loop's function is called twice and, being variadic, is not inlined:
// its one loop is entered twice, and only the second entry fails.
#include <stdarg.h>
extern void __VERIFIER_error(void);
static unsigned seen;
static void count(unsigned n, ...) {
  va_list ap;
  va_start(ap, n);
  unsigned bad = va_arg(ap, unsigned);
  va_end(ap);
  for (unsigned i = 0; i < n; ++i) {
    seen = i;
    if (i == bad) __VERIFIER_error();
  }
}
int main(void) {
  count(1, 1000u);
  count(100, 5u);
}
