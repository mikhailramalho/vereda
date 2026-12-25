// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include "sc_posix_review.h"

struct Arg { int *data; unsigned index; };
int values[] = {11, 22, 33};

static void check(struct Arg *a) {
  A(a->index < 3);
  A(a->data[a->index] == (a->index + 1) * 11);
}

static void *worker(void *arg) {
  check(arg);
  return 0;
}

int main(void) {
  pthread_t threads[2];
  struct Arg args[2];
  for (unsigned i = 0; i < 2; ++i) {
    args[i].data = values;
    args[i].index = i;
  }
  for (unsigned i = 0; i < 2; ++i)
    pthread_create(threads + i, 0, worker, args + i);
  for (unsigned i = 0; i < 2; ++i)
    pthread_join(threads[i], 0);
}
