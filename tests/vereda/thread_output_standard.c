// EXPECT: ^VERIFICATION SUCCESSFUL$
// The null worker argument also exercises publication with assertions enabled.
#include <pthread.h>
#include <stdio.h>

static void *worker(void *arg) {
  fputc('a', stdout);
  return NULL;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, NULL, worker, NULL);
  fputc('b', stderr);
  pthread_join(t, NULL);
  return 0;
}
