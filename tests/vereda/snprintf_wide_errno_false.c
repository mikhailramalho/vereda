// RUN: --unwind 8
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <wchar.h>
int main(void) {
  wchar_t w[] = {0x100, 0};
  char b[16];
  errno = 0;
  int r = snprintf(b, sizeof b, "%ls", w);
  if (r < 0)
    assert(errno != EILSEQ);
}
