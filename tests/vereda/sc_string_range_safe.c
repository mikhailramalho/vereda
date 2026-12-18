// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"

#include <string.h>

char buf[5];

void *worker(void *arg) {
  strncpy(buf, "a", sizeof buf);
  strcat(buf, "b");
  strncat(buf, "cd", 1);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  if ((strlen(buf) == 3 && strcmp(buf, "abc") == 0) != 1) reach_error();
}
