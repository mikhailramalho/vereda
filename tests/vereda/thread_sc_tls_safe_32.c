// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --ub-data-race-check
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <stdlib.h>
void reach_error(void) { abort(); }
static _Thread_local unsigned long long value;
static void *worker(void *p) { *(unsigned long long *)p = 9; return 0; }
int main(void) {
  pthread_t a;
  unsigned long long *p = &value;
  *p = 0;
  pthread_create(&a, 0, worker, p);
  pthread_join(a, 0);
  if (*p != 9) reach_error();
  return 0;
}
