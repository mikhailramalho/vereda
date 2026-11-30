// RUN: --unwind 4
// RUN: -m32 --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// main's argv is not null, and argv[0] .. argv[argc - 1] point to strings
// with argv[argc] null after them (C17 5.1.2.2.1p2); envp is not null.
#include <string.h>
extern void __VERIFIER_assert(int);
int main(int argc, char **argv, char **envp) {
  __VERIFIER_assert(argc >= 0);
  if (argc == 2) {
    __VERIFIER_assert(argv[1] != 0 && argv[2] == 0);
    if (strcmp(argv[1], "-v") == 0)
      return 1;
  }
  if (envp[0])
    return envp[0][0];
  return 0;
}
