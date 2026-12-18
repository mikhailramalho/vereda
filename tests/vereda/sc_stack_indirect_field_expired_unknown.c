// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: invalid synchronization, shared storage or initialization
#include <pthread.h>
#include "../concurrency_native.h"
#include <stddef.h>
struct record { int value; pthread_mutex_t lock; int key; };
struct args { int *interior; };

void *worker(void *arg) {
  struct record *r = (struct record *)((char *)((struct args *)arg)->interior - offsetof(struct record, key));
  pthread_mutex_lock(&r->lock);
  r->value = 7;
  pthread_mutex_unlock(&r->lock);
  return 0;
}
pthread_t t;
struct args a;
__attribute__((noinline)) void launch(void) {
  struct record r;
  r.value = 4;
  pthread_mutex_init(&r.lock, 0);
  a.interior = &r.key;
  pthread_create(&t, 0, worker, &a);
}
int main(void) {
  launch();
  pthread_join(t, 0);
}
