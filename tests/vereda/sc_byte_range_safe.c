// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"

#include <string.h>

char buf[6];
char *src = buf, *dst;

void *worker(void *arg) {
  __builtin_memcpy(&dst, &src, sizeof dst);
  memset(buf, 'x', sizeof buf);
  memcpy(buf, "ab", 3);
  memmove(buf + 1, buf, 3);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  if ((dst == buf && memcmp(buf, "aab", 4) == 0 && buf[4] == 'x') != 1) reach_error();
}
