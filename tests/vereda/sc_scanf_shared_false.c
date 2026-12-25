// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^FALSE_REACH$
#include <pthread.h>
#include <stdio.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
int value;
void *worker(void *unused) {
  scanf("%d", &value);
  return 0;
}
int main(void) {
#ifdef VEREDA_NATIVE
  ungetc('7', stdin);
#endif
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  if (value) reach_error();
}
