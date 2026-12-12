// RUN: --ub-uninit-check -DCALL=0
// RUN: --ub-uninit-check -DCALL=1
// RUN: --ub-uninit-check -DCALL=2
// RUN: --ub-uninit-check -DCALL=3
// RUN: --ub-uninit-check -DCALL=4
// RUN: --ub-uninit-check -DCALL=0 -m32
// RUN: --ub-uninit-check -DCALL=4 -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: read of uninitialised memory
// An uninitialised byte before a string's zero, or an uninitialised
// pointer in execv's argv before its null, is read (#1488).
#include <regex.h>
#include <stdio.h>
#include <unistd.h>
int main(void) {
  char s[3];
  s[0] = '#';
  s[2] = 0;
#if CALL == 0
  puts(s);
#elif CALL == 1
  printf("%s", s);
#elif CALL == 2
  regex_t re;
  if (!regcomp(&re, s, 0))
    regfree(&re);
#elif CALL == 3
  char *argv[] = {s, 0};
  execv("/nonexistent", argv);
#else
  char t[] = "#";
  char *argv[3];
  argv[0] = t;
  argv[2] = 0;
  execv("/nonexistent", argv);
#endif
  return 0;
}
