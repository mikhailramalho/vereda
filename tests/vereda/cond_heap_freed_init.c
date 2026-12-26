// A condition variable must not be initialized in a freed heap block.
// RUN: --property valid-memsafety --k-induction
// EXPECT: ^VERIFICATION UNKNOWN.*storage is not live
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <pthread.h>
#include <stdlib.h>

pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;

int main(void) {
  pthread_cond_t *c = malloc(sizeof *c);
  if (!c)
    return 0;
  pthread_mutex_lock(&m);
  free(c);
  pthread_cond_init(c, 0);
  pthread_mutex_unlock(&m);
}
