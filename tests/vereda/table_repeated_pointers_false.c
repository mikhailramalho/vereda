// As table_repeated_pointers.c, but the second claim is wrong for entry 11.
// RUN: --unwind 25
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);

int g0 = 5, pair[2] = {-9, 7};

int main(void) {
  int *table[24];
  for (int i = 0; i < 24; i++)
    table[i] = i % 8 == 3 ? &pair[0] : i == 10 ? &pair[1] : &g0;
  unsigned j = __VERIFIER_nondet_uint(), k = __VERIFIER_nondet_uint();
  if (j >= 24 || k >= 24)
    abort();
  assert(*table[j] == (j % 8 == 3 ? -9 : j == 10 ? 7 : 5));
  volatile char byte = ((char *)table)[k];
  assert(table[k] == (k % 16 == 3 ? &pair[0] : k == 10 ? &pair[1] : &g0));
  return 0;
}
