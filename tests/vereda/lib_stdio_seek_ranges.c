// RUN: --unwind 5
// RUN: -m32 --unwind 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
#define _GNU_SOURCE
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <unistd.h>

int main(void) {
  assert(lseek(-1, 0, SEEK_SET) == -1);
  assert(errno == EBADF);
  assert(lseek64(-1, 0, SEEK_SET) == -1);
  assert(errno == EBADF);
  (void)lseek(STDIN_FILENO, 0, SEEK_CUR);
  FILE *s = tmpfile();
  if (!s)
    return 0;
  int a = fseeko(s, 0, SEEK_SET);
  int b = fseeko64(s, 0, SEEK_CUR);
  assert((a == 0 || a == -1) && (b == 0 || b == -1));
  fclose(s);
}
