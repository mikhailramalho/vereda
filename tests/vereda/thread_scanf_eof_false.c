// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^FALSE_REACH$
// The prefix before the first spawn must also preserve an unassigned value.
#include <pthread.h>
#include <stdio.h>
extern void reach_error(void);
static int value = 71;
static void *worker(void *arg) {
  if (value == 71) reach_error();
  return 0;
}
int main(void) {
  pthread_t t;
  if (scanf("%d", &value) != EOF) return 0;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
