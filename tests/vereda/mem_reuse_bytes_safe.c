// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// As mem_reuse_bytes_false.c, but the first block is still live.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void reach_error(void) { abort(); }

int main(void) {
  unsigned char saved[sizeof(int *)], now[sizeof(int *)];
  int *p = malloc(4);
  if (!p) return 0;
  for (unsigned i = 0; i < sizeof p; i++) saved[i] = ((unsigned char *)&p)[i];
  *p = 1;
  int *q = malloc(4);
  if (!q) return 0;
  for (unsigned i = 0; i < sizeof q; i++) now[i] = ((unsigned char *)&q)[i];
  int same = 1;
  for (unsigned i = 0; i < sizeof q; i++)
    if (saved[i] != now[i]) same = 0;
  if (same) reach_error();
  return 0;
}
