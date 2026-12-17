// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <pthread.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
#include <stdio.h>
#include <unistd.h>
void *worker(void *unused) {
  sleep(1);
  printf("value %d", 42);
  if (puts("message") >= 0) reach_error();
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
