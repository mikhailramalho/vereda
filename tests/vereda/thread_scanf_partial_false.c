// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^FALSE_REACH$
// A partial assignment can preserve a later field and modify the first one.
#include <pthread.h>
#include <stdio.h>
extern void reach_error(void);
static long long value;
static int other = 9;
static void *worker(void *arg) {
  if (scanf("%3lli%d", &value, &other) == 1 && value == -97 && other == 9)
    reach_error();
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
