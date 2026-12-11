// RUN: --unwind 12
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <getopt.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char p[] = "p", a[] = "--answer", b[] = "42";
  char *argv[] = {p, a, b, 0};
  int flag = -1, index = -1;
  struct option longopts[] = {{"answer", required_argument, &flag, 77}, {0, 0, 0, 0}};
  // "+": the first call permutes nothing, so argv keeps its elements.
  int c = getopt_long(3, argv, "+:a:", longopts, &index);
  __VERIFIER_assert(c != 0 || flag == 77);
  __VERIFIER_assert(flag == -1 || flag == 77);
  __VERIFIER_assert(index == -1 || index == 0);
  __VERIFIER_assert(argv[0] == p && argv[3] == 0);
  __VERIFIER_assert(argv[1] == a || argv[1] == b);
  __VERIFIER_assert(argv[2] == a || argv[2] == b);
  int valid = optarg == 0;
  for (unsigned i = 0; i < sizeof p; ++i)
    valid |= optarg == p + i;
  for (unsigned i = 0; i < sizeof a; ++i)
    valid |= optarg == a + i;
  for (unsigned i = 0; i < sizeof b; ++i)
    valid |= optarg == b + i;
  __VERIFIER_assert(valid);
  return 0;
}
