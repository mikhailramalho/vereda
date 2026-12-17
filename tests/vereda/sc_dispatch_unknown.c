// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
#include <pthread.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
#ifdef VEREDA_NATIVE
static int __VERIFIER_nondet_int(void) { return 0; }
#else
extern int __VERIFIER_nondet_int(void);
#endif
void publish(void) {}
void (*callback)(void) = publish;
void *worker(void *unused) {
  callback();
  return 0;
}
int main(void) {
  pthread_t t;
  if (__VERIFIER_nondet_int()) callback = 0;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
