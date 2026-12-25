// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^FALSE_REACH$
// Positive input 128 40000 3000000000 can set each sign bit.
#include <pthread.h>
#include <stdio.h>
extern void reach_error(void);
static signed char a;
static short b;
static int c;
static void *worker(void *arg) {
  if (scanf("%3hhd %5hd %10d", &a, &b, &c) == 3 &&
      a == -128 && b == -25536 && c == -1294967296)
    reach_error();
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
