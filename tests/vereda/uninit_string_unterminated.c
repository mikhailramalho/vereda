// RUN: --ub-uninit-check -DCALL=0
// RUN: --ub-uninit-check -DCALL=1
// RUN: --ub-uninit-check -DCALL=2
// RUN: --ub-uninit-check -DCALL=3
// RUN: --ub-uninit-check -DCALL=0 -m32
// RUN: --ub-uninit-check -DCALL=3 -m32
// RUN: -DCALL=0
// RUN: -DCALL=1
// RUN: -DCALL=2
// RUN: -DCALL=3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: array bounds violated
// A string with no zero read by puts, printf's %s, a bodyless regcomp and
// execv's argv fails its bounds check with or without --ub-uninit-check
// (#1488).
#include <regex.h>
#include <stdio.h>
#include <unistd.h>
int main(void) {
  char s[1] = {'#'};
#if CALL == 0
  puts(s);
#elif CALL == 1
  printf("%s", s);
#elif CALL == 2
  regex_t re;
  if (!regcomp(&re, s, 0))
    regfree(&re);
#else
  char *argv[] = {s, 0};
  execv("/nonexistent", argv);
#endif
  return 0;
}
