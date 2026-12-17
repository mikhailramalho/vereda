// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL
#include <pthread.h>
#include "../concurrency_native.h"
#include <stddef.h>
struct record { int value; pthread_mutex_t lock; int key; };
void *worker(void *arg) {
  struct record *r = (struct record *)((char *)arg - offsetof(struct record, key));
  pthread_mutex_lock(&r->lock);
  r->value += r->key;
  pthread_mutex_unlock(&r->lock);
  return 0;
}
void run(struct record *r) {
  pthread_t t;
  pthread_mutex_init(&r->lock, 0);
  pthread_create(&t, 0, worker, &r->key);
  pthread_join(t, 0);
  pthread_mutex_destroy(&r->lock);
}
int main(void) {
  struct record r;
  r.value = 4;
  r.key = 3;
  run(&r);
  if (r.value != 7) reach_error();
}
