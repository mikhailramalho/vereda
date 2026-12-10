// Constant-size heap leaves, null leaves and integer provenance can share
// a table read. The integer leaf must retain its unknown size.
// RUN: -m32 --no-summarize-array-loops
// RUN: -m64 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
extern size_t __vereda_object_size(const void *);

int main(void) {
  char *table[4];
  table[0] = malloc(4);
  table[1] = malloc(8);
  table[2] = 0;
  table[3] = (char *)(uintptr_t)__VERIFIER_nondet_uint();
  unsigned i = __VERIFIER_nondet_uint();
  __VERIFIER_assume(i < 4);
  size_t size = __vereda_object_size(table[i]);
  if (i < 2 && table[i])
    __VERIFIER_assert(size == (i == 0 ? 4 : 8));
  if (i == 2)
    __VERIFIER_assert(size == 0);
  return 0;
}
