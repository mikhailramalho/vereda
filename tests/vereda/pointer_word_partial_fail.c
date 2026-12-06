// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
#include <stdint.h>
#include <stdlib.h>

struct box { int *volatile pointer; };
extern void reach_error(void);

int main(void) {
  int value = 7;
  struct box *p = malloc(sizeof *p);
  if (!p) abort();
  p->pointer = &value;
  volatile unsigned char *byte = (volatile unsigned char *)&p->pointer;
  *byte ^= 1;
  if ((uintptr_t)p->pointer != (uintptr_t)&value)
    reach_error();
}
