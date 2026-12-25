// RUN: --property termination --max-k-step 6
// EXPECT: ^VERIFICATION (SUCCESSFUL|UNKNOWN)
// EXPECT-NOT: FALSE_TERMINATION
// Another thread gets the struct's address and ends the loop.
#include <pthread.h>
struct state { int stop, other; };
static void *run(void *arg) {
  ((struct state *)arg)->stop = 1;
  return 0;
}
int main(void) {
  struct state s;
  pthread_t t;
  s.stop = 0;
  pthread_create(&t, 0, run, &s);
  while (!s.stop)
    ;
  return 0;
}
