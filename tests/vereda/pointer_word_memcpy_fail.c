// RUN: -m32 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
#include <string.h>

struct box { int *volatile pointer; };
extern void reach_error(void);

int main(void) {
  int first = 7, second = 9;
  struct box *p = malloc(sizeof *p);
  if (!p) abort();
  p->pointer = &first;
  int *source = &second;
  volatile size_t count = sizeof source;
  memcpy((void *)&p->pointer, &source, count);
  if (p->pointer != &first)
    reach_error();
}
