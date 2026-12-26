// RUN: -m32 --property unreach-call --k-induction --max-k-step 4
// RUN: -m64 --property unreach-call --k-induction --max-k-step 4
// RUN: -m32 --property valid-memsafety --k-induction --max-k-step 4
// RUN: -m64 --property valid-memsafety --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"
#include <stdlib.h>

struct item { int value; pthread_cond_t cv; };
int main(void) {
  struct item *p = malloc(sizeof *p);
  if (!p) return 0;
  p->value = 7;
  if (!pthread_cond_init(&p->cv, 0)) {
    pthread_cond_signal(&p->cv);
    pthread_cond_destroy(&p->cv);
  }
  if (p->value != 7) reach_error();
  free(p);
}
