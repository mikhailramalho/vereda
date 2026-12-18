// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"

struct entry { int tag; pthread_t id; } table[2];
struct entry *selected;
int done;
void *worker(void *arg) {
  done = 1;
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  table[1].tag = 42;
  table[1].id = t;
  selected = &table[1];
  pthread_join(selected->id, 0);
  if (!done || table[1].tag != 42) reach_error();
  return 0;
}
