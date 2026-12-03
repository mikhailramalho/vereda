// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// valid-memtrack (#32): the C library keeps a stream open, so a stream never
// closed is not lost (loop-industry-pattern/aiob_4).
#include <stdio.h>
int main(void) {
  FILE *f = fopen("in", "r");
  if (!f)
    return 0;
  return fgetc(f) == 'x';
}
