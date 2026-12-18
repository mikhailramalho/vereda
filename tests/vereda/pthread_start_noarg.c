// RUN: --std=c99 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --std=c99 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
extern void reach_error(void);
static int result;
static void *worker() {
  result = 42;
  return 0;
}
int main(void) {
  pthread_t thread;
  pthread_create(&thread, 0, worker, 0);
  pthread_join(thread, 0);
  if (result != 42) reach_error();
}
