// Both entries can write the FILE's user buffer before a flush.
// RUN: --unwind 5 -DUNLOCKED=0
// RUN: --unwind 5 -DUNLOCKED=1
// RUN: -m32 --unwind 5 -DUNLOCKED=0
// RUN: -m32 --unwind 5 -DUNLOCKED=1
// EXPECT: ^VERIFICATION FAILED$
#define _GNU_SOURCE
#include <assert.h>
#include <stdio.h>
int main(void) {
  char bytes[8] = "hello";
  FILE *s = fmemopen(bytes, sizeof bytes, "w");
  if (!s)
    return 0;
  setvbuf(s, NULL, _IONBF, 0);
  bytes[0] = 'X';
#if UNLOCKED
  fputs_unlocked("hi", s);
#else
  fputs("hi", s);
#endif
  assert(bytes[0] == 'X');
  fclose(s);
}
