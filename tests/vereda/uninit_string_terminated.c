// RUN: --ub-uninit-check -DCALL=0
// RUN: --ub-uninit-check -DCALL=1
// RUN: --ub-uninit-check -DCALL=2
// RUN: --ub-uninit-check -DCALL=3
// RUN: --ub-uninit-check -DCALL=0 -m32
// RUN: --ub-uninit-check -DCALL=3 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The bytes after a string's zero are not read, so they need no
// initialisation (#1488).
#include <regex.h>
#include <stdio.h>
#include <unistd.h>
int main(void) {
  char s[3];
  s[0] = '#';
  s[1] = 0;
#if CALL == 0
  puts(s);
#elif CALL == 1
  printf("%s", s);
#elif CALL == 2
  regex_t re;
  if (!regcomp(&re, s, 0))
    regfree(&re);
#else
  char *argv[] = {s, 0, s};
  argv[2] = 0;
  execv("/nonexistent", argv);
#endif
  return 0;
}
