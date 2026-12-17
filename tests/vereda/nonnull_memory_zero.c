// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: null pointer passed as argument
#include <string.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  char a[4] = {0};
  char *p = __VERIFIER_nondet_int() ? a : 0;
  switch (__VERIFIER_nondet_int()) {
  case 0: memcpy(p, a, 0); break;
  case 1: memcpy(a, p, 0); break;
  case 2: memmove(p, a, 0); break;
  case 3: memmove(a, p, 0); break;
  case 4: memset(p, 1, 0); break;
  case 5: memcmp(p, a, 0); break;
  case 6: memcmp(a, p, 0); break;
  case 7: { void *(*fp)(void *, int, size_t) = memset; fp(p, 1, 0); break; }
  default: memchr(p, 1, 0); break;
  }
  return 0;
}
