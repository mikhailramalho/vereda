// RUN: -m32 -DSTRIDE --property-file %S/properties/termination.prp --max-k-step 1
// RUN: -m64 -DSTRIDE --property-file %S/properties/termination.prp --max-k-step 1
// EXPECT: ^TRUE$
// The even stride may skip the zero, but the scan can then go on only by
// reading past the array, which the termination property assumes away.
#include <alloca.h>
extern int __VERIFIER_nondet_int(void);
extern char __VERIFIER_nondet_char(void);
void scan(char *p, char *q) {
#ifdef OVERWRITE
  *q = 1;
#endif
  while (*p != 0) {
#ifdef STRIDE
    p += 2;
#else
    ++p;
#endif
  }
}
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1) return 0;
  char *s = alloca(n);
  for (int i = 0; i < n; ++i)
    s[i] = __VERIFIER_nondet_char();
#if defined(OVERWRITE) || defined(STRIDE)
  s[n - 1] = 0;
#endif
  scan(s, s + (n - 1));
}
