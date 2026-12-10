// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// An output error before %n preserves the incoming target, not a count.
#define _GNU_SOURCE
#include <assert.h>
#include <stdio.h>
int main(void) {
  FILE *f = fopen("/dev/full", "w");
  if (!f)
    return 0;
  setvbuf(f, NULL, _IONBF, 0);
  int n = -7;
  fprintf(f, "%5000d%n", 7, &n);
  assert(n == -7 || n == 5000);
  fclose(f);
  return 0;
}
