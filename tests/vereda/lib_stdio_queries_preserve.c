// RUN: --unwind 5
// RUN: -m32 --unwind 5
// RUN: --unwind 5 --ub-uninit-check
// RUN: -m32 --unwind 5 --ub-uninit-check
// EXPECT: ^VERIFICATION SUCCESSFUL$
#define _GNU_SOURCE
#include <assert.h>
#include <stdio.h>
#include <stdio_ext.h>
#include <unistd.h>

int main(void) {
  char bytes[16] = "hello";
  FILE *s = fmemopen(bytes, sizeof bytes, "r+");
  if (!s)
    return 0;
  bytes[1] = 'X';
  assert(ferror_unlocked(s) >= 0);
  assert(fileno(s) >= -1);
  int reading = __freading(s);
  assert(reading == 0 || reading == 1);
  (void)__fpending(s);
  assert(bytes[1] == 'X');
  fclose(s);
}
