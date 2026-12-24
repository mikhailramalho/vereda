// Each worker uses its own local and its own heap block.
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: Static race check
// EXPECT: ^TRUE$
#include <pthread.h>
#include <stdlib.h>
#include <stdatomic.h>
extern int __VERIFIER_nondet_int(void);
extern void abort(void);
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER, n = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t c = PTHREAD_COND_INITIALIZER;
int x, turn;
static void set(int *p) { *p = 1; }
void *w(void *arg) {
  int l = 0;
  pthread_mutex_lock(&m); x = __VERIFIER_nondet_int(); pthread_mutex_unlock(&m);
  set(&l);
  int *h = malloc(sizeof *h);
  if (h) { *h = l; free(h); }
  return 0;
}
int main(void) {
  pthread_t t[2];
  for (int i = 0; i < 2; i++) pthread_create(&t[i], 0, w, 0);
  pthread_join(t[0], 0);
  pthread_join(t[1], 0);
  return 0;
}
