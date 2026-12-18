// EXPECT: ^VERIFICATION FAILED$
#include <pthread.h>
#include <stdio.h>

extern void __VERIFIER_assert(int);

static void *worker(void *arg) {
  size_t n = fwrite("abcd", 2, 2, stdout);
  // A short write can complete just one of the two elements.
  __VERIFIER_assert(n != 1);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
