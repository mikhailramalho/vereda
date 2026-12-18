// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"

static void *(*start)(void *);
static pthread_attr_t a, b, *selected;
static int x;

static void *first(void *p) { x = 1; return p; }
static void *second(void *p) { x = 2; return p; }

int main(void) {
  pthread_t thread;
  int pick = __VERIFIER_nondet_int();
  pthread_attr_init(&a);
  pthread_attr_init(&b);
  selected = pick ? &a : &b;
  pthread_attr_setdetachstate(selected, PTHREAD_CREATE_JOINABLE);
  start = pick ? first : second;
  pthread_create(&thread, selected, start, 0);
  pthread_join(thread, 0);
  pthread_attr_destroy(&a);
  pthread_attr_destroy(&b);
  if (x != (pick ? 1 : 2)) reach_error();
}
