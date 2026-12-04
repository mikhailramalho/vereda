// RUN: --unwind 12
// RUN: --unwind 12 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stddef.h>
extern size_t __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern void *__memset_chk(void *, int, size_t, size_t);
extern void *__memcpy_chk(void *, const void *, size_t, size_t);
extern void *__memmove_chk(void *, const void *, size_t, size_t);
extern void *__mempcpy_chk(void *, const void *, size_t, size_t);
extern char *__strcpy_chk(char *, const char *, size_t);
int main(void) {
  size_t cap = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(cap >= 4 && cap <= 8);
  char a[8] = {0}, b[8] = "abc";
  assert(__memset_chk(a, 'x', 4, cap) == a);
  assert(a[0] == 'x' && a[3] == 'x' && a[4] == 0);
  assert(__memcpy_chk(a, b, 4, cap) == a);
  assert(a[0] == 'a' && a[2] == 'c' && a[3] == 0);
  assert(__memmove_chk(a + 1, a, 3, cap) == a + 1);
  assert(a[0] == 'a' && a[1] == 'a' && a[2] == 'b' && a[3] == 'c');
  assert(__memmove_chk(a, a + 1, 3, cap) == a);
  assert(a[0] == 'a' && a[1] == 'b' && a[2] == 'c');
  assert(__mempcpy_chk(a, b, 4, cap) == a + 4);
  assert(a[0] == 'a' && a[2] == 'c' && a[3] == 0);
  a[0] = 'z';
  a[3] = 'y';
  assert(__strcpy_chk(a, b, cap) == a);
  assert(a[0] == 'a' && a[2] == 'c' && a[3] == 0);
}
