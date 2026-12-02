// fgets ends what it reads with a NUL within the n bytes it is given (C17
// 7.21.7.2), so reading the line back stays in the buffer: the pattern of
// the Juliet CWE129_fgets good tasks (#714).
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern void __VERIFIER_assert(int);

int main(void) {
  char buf[14] = {0};
  if (fgets(buf, 14, stdin)) {
    int data = atoi(buf);
    (void)data;
    __VERIFIER_assert(strlen(buf) < 14);
  }
  return 0;
}
