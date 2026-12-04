// RUN: -m64 --unwind 6 --no-unwinding-assertions
// RUN: -m32 --unwind 6 --no-unwinding-assertions
// EXPECT: ^VERIFICATION SUCCESSFUL$
// envp holds a nondet number of strings, maybe none, then a null pointer;
// reading each up to its NUL, or with strlen, stays in its object (#863).
#include <string.h>
extern void __VERIFIER_assert(int);
int main(int argc, char **argv, char **envp) {
  (void)argc;
  (void)argv;
  int r = 0;
  for (int i = 0; envp[i]; ++i) {
    size_t len = strlen(envp[i]);
    __VERIFIER_assert(envp[i][len] == 0);
    r += envp[i][0];
  }
  return r;
}
