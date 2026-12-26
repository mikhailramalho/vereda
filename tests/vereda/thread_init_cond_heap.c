// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <stdlib.h>
int main(void) {
  pthread_mutex_t m;
  pthread_cond_t *c = malloc(sizeof *c);
  if (!c) return 0;
  pthread_mutex_init(&m, 0);
  pthread_cond_init(c, 0);
  pthread_cond_signal(c);
  pthread_cond_destroy(c);
  pthread_mutex_destroy(&m);
  free(c);
  return 0;
}
