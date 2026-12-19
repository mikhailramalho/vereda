#include <pthread.h>
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);

static void *worker(void *arg) {
  int n = 0;
  while (__VERIFIER_nondet_int() && n < 100)
    ++n;
  if (n > LIMIT)
    reach_error();
  return 0;
}

int main(void) {
  pthread_t id;
  pthread_create(&id, 0, worker, 0);
  pthread_join(id, 0);
  return 0;
}
