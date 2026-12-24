// RUN: -m32 --multi-property
// EXPECT: ^Properties: 3 checked, 0 passed, 3 failed
// A new object has another number than the dead one before it: two calls'
// locals, two iterations' locals, and a block after a free.
#include <assert.h>
#include <stddef.h>
#include <stdlib.h>
size_t __VERIFIER_pointer_object(const void *);
extern void use(char *);
__attribute__((noinline)) char *frame(void) {
  char x[4];
  use(x);
  char *volatile p = x;
  return p;
}
int main(void) {
  char *a = frame(), *b = frame(), *s[2];
  assert(__VERIFIER_pointer_object(a) == __VERIFIER_pointer_object(b));
  for (int i = 0; i < 2; i++) { char y[4]; use(y); s[i] = y; }
  assert(__VERIFIER_pointer_object(s[0]) == __VERIFIER_pointer_object(s[1]));
  a = malloc(4);
  if (!a) return 0;
  free(a);
  b = malloc(4);
  if (!b) return 0;
  assert(__VERIFIER_pointer_object(a) == __VERIFIER_pointer_object(b));
}
