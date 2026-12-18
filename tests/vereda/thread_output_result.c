// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <stdio.h>

extern void __VERIFIER_assert(int);

static void *worker(void *arg) {
  size_t n = fwrite("abcd", 2, 2, stdout);
  __VERIFIER_assert(n <= 2);
  __VERIFIER_assert(fwrite("abcd", 0, 2, stdout) == 0);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
