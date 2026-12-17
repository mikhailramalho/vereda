// RUN: --memory-model sc --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
extern void reach_error(void);

int x, y, result;

void *worker(void *arg) {
  x = 1;
  result = x != 1 || y;
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  y = 1;
  int r = y != 1 || x;
  pthread_join(t, 0);
  if (!r && !result) reach_error();
}
