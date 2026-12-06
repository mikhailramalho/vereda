// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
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
