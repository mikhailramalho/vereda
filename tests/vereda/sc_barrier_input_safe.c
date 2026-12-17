// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
#include <stdio.h>
pthread_barrier_t barrier;
void *worker(void *unused) {
  pthread_barrier_wait(&barrier);
  return 0;
}
int main(void) {
  pthread_t t;
  unsigned count;
#ifdef VEREDA_NATIVE
  ungetc('2', stdin);
#endif
  if (scanf("%u", &count) != 1 || count < 2 || count > 3) return 0;
  pthread_barrier_init(&barrier, 0, count);
  pthread_create(&t, 0, worker, 0);
  pthread_barrier_wait(&barrier);
  if (count == 3) reach_error();
}
