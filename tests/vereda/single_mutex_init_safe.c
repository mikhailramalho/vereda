// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"
pthread_mutex_t m;
int main(void) {
  if (pthread_mutex_init(&m, 0) != 0) reach_error();
  return 0;
}
