// RUN: -m32 --unwind 6
// RUN: -m64 --unwind 6
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <limits.h>
#include <errno.h>
#include <string.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char buf[32] = "unchanged";
  int count = -1;
  int r = snprintf(buf, 6, "%+0*.*d%n!", 5, 3, -7, &count);
  __VERIFIER_assert(r == 6 && count == 5);
  __VERIFIER_assert(strcmp(buf, " -007") == 0 && buf[6] == 'g');
  r = snprintf(buf, sizeof buf, "%#x:%#o:%hhu", 42u, 8u, 257u);
  __VERIFIER_assert(r == 10 && strcmp(buf, "0x2a:010:1") == 0);
  r = snprintf(buf, 0, "%d%n", 123, &count);
  __VERIFIER_assert(r == 3 && count == 3 && buf[0] == '0');
  r = snprintf(buf, 2, "%c%u", 'x', 42u);
  __VERIFIER_assert(r == 3 && buf[0] == 'x' && buf[1] == 0);
  r = snprintf(buf, sizeof buf, "%3$*1$.*2$d%4$n", 4, 2, 7, &count);
  __VERIFIER_assert(r == 4 && count == 4 && strcmp(buf, "  07") == 0);
  int before = 77, after = 77;
  errno = 0;
  r = snprintf(buf, 2, "X%.*d%nZ%n", INT_MAX, 0, &before, &after);
  __VERIFIER_assert(r == -1 && before == -1 && after == -1 && errno == EOVERFLOW && buf[0] == 'X' && buf[1] == 0);
}
