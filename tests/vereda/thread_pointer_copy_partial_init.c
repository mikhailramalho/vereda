// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: invalid shared pointer escape
// A single initialized byte keeps the ordinary publication check.
#include <pthread.h>
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int x, y, *slots[2];

static void publish(void) {
  int *copy[2];
  unsigned count = __VERIFIER_nondet_int() ? 1 : 2;
  for (unsigned i = 0; i < count; ++i) copy[i] = &x;
  ((unsigned char *)&copy[1])[0] = 1;
  for (unsigned i = 0; i < 2; ++i) slots[i] = copy[i];
}

static void *worker(void *p) {
  if (slots[0] != &x || slots[1] != &y) reach_error();
  return 0;
}

int main(void) {
  pthread_t t;
  publish();
  slots[1] = &y;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
