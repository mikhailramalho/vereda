#include <pthread.h>

extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int x, y, *slots[2];

// A growth loop fills count slots, then copies the entire capacity.
// Either all slots are initialized or the last is indeterminate.
static void publish(void) {
  int *copy[2];
  unsigned count = __VERIFIER_nondet_int() ? 1 : 2;
  for (unsigned i = 0; i < count; ++i) copy[i] = &x;
  for (unsigned i = 0; i < 2; ++i) slots[i] = copy[i];
}
