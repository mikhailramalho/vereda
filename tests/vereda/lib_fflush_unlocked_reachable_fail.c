// A flush may update the FILE's user buffer; it must not become read-only.
// RUN: --unwind 5
// RUN: -m32 --unwind 5
// RUN: --unwind 5 -DFLUSH_ALL=1
// RUN: -m32 --unwind 5 -DFLUSH_ALL=1
// EXPECT: ^VERIFICATION FAILED$
#define _GNU_SOURCE
#include <assert.h>
#include <stdio.h>
int main(void) {
  char bytes[8] = "hello";
  FILE *s = fmemopen(bytes, sizeof bytes, "w");
  if (!s)
    return 0;
  fputs("hi", s);
  bytes[0] = 'X';
#ifdef FLUSH_ALL
  fflush_unlocked(NULL);
#else
  fflush_unlocked(s);
#endif
  assert(bytes[0] == 'X');
  fclose(s);
}
