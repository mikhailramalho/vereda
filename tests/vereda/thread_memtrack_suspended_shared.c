// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <stdlib.h>

// The worker publishes a pointer in main's record while main is suspended.
// Process exit must use the final shared bytes of this slot.
struct record { void *saved; };

static void *worker(void *arg) {
  struct record *r = arg;
  r->saved = malloc(8);
  exit(0);
}

int main(void) {
  struct record r;
  pthread_t t;
  pthread_create(&t, 0, worker, &r);
  pthread_join(t, 0);
  return 0;
}
