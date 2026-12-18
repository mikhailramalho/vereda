// RUN: --unwind 1 --property-file %S/properties/unreach-call.prp
// EXPECT: ^FALSE_REACH$
#include <pthread.h>
#include <string.h>
#include <stdlib.h>
void reach_error(void) { abort(); }
static void *worker(void *arg) {
  char a[24], b[24];
  memset(a, 7, sizeof a); memcpy(b, a, sizeof b);
  if (b[23] == 7) reach_error();
  return 0;
}
int main(void) {
  pthread_t t; pthread_create(&t, 0, worker, 0); pthread_join(t, 0); return 0;
}
