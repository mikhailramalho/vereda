// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// One thread: a new key can take the number of a deleted one, on some paths only.
#include <pthread.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
static int __VERIFIER_nondet_int(void) { return NONDET; }
#else
extern void reach_error(void);
int __VERIFIER_nondet_int(void);
#endif
int main(void) {
  pthread_key_t k[4], a, b, c;
  for (int i = 0; i < 4; ++i)
    if (pthread_key_create(&k[i], 0)) reach_error();
  int some = __VERIFIER_nondet_int() != 0;
  pthread_key_delete(k[2]);
  if (some) pthread_key_delete(k[1]);
  if (pthread_key_create(&a, 0) || pthread_key_create(&b, 0) || pthread_key_create(&c, 0))
    reach_error();
  if (a == k[1]) reach_error();
  return 0;
}
