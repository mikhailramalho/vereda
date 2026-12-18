#include <pthread.h>
#include <stdio.h>

extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
static char data[] = {'a', 'b', 0, 'd', 'e', 0};

static void *writer(void *arg) {
  data[INDEX] = 'x';
  return 0;
}
