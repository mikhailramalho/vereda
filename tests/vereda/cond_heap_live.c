// A condition variable used only while its heap block is live is safe.
// RUN: --property valid-memsafety --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <stdlib.h>

pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;

int main(void) {
  pthread_cond_t *c = malloc(sizeof *c);
  if (!c)
    return 0;
  pthread_mutex_lock(&m);
  pthread_cond_init(c, 0);
  pthread_cond_signal(c);
  pthread_cond_destroy(c);
  free(c);
  pthread_mutex_unlock(&m);
}
