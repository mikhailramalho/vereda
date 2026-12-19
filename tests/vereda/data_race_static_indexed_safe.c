// Mutex-protected indexed array accessed through a pointer argument, with
// pthread_mutex_init before spawn, is proved race-free statically (#15).
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: Static race check
// EXPECT: ^TRUE$
#include <pthread.h>
#include <stdio.h>

extern unsigned __VERIFIER_nondet_uint(void);

static unsigned buf[8];
static unsigned top = 0;
static pthread_mutex_t m;

static void push(unsigned *p, unsigned v) {
  if (top < 8) {
    p[top] = v;
    ++top;
  } else {
    puts("full");
  }
}

static void *worker(void *arg) {
  unsigned *p = (unsigned *)arg;
  for (int i = 0; i < 4; ++i) {
    pthread_mutex_lock(&m);
    push(p, __VERIFIER_nondet_uint());
    pthread_mutex_unlock(&m);
  }
  return 0;
}

int main(void) {
  pthread_t t1, t2;
  pthread_mutex_init(&m, 0);
  pthread_create(&t1, 0, worker, buf);
  pthread_create(&t2, 0, worker, buf);
  pthread_join(t1, 0);
  pthread_join(t2, 0);
  return 0;
}
