// Raw declarations keep the null call instead of importing nonnull attributes.
// RUN: --unwind 3 -DQUERY=0
// RUN: --unwind 3 -DQUERY=1
// RUN: --unwind 3 -DQUERY=2
// RUN: --unwind 3 -DQUERY=3
// RUN: --unwind 3 -DQUERY=4
// RUN: -m32 --unwind 3 -DQUERY=0
// RUN: -m32 --unwind 3 -DQUERY=1
// RUN: -m32 --unwind 3 -DQUERY=2
// RUN: -m32 --unwind 3 -DQUERY=3
// RUN: -m32 --unwind 3 -DQUERY=4
// EXPECT: ^VERIFICATION FAILED$
#include <stddef.h>
extern int error_query(void *) __asm__("ferror_unlocked");
extern int fd_query(void *) __asm__("fileno");
extern int reading_query(void *) __asm__("__freading");
extern size_t pending_query(void *) __asm__("__fpending");
extern int seek_query(void *, long, int) __asm__("fseeko");
int main(void) {
#if QUERY == 0
  return error_query(NULL);
#elif QUERY == 1
  return fd_query(NULL);
#elif QUERY == 2
  return reading_query(NULL);
#elif QUERY == 3
  return (int)pending_query(NULL);
#else
  return seek_query(NULL, 0, 0);
#endif
}
