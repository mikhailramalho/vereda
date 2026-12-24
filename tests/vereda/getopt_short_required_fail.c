// RUN: --unwind 10
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: main\.assertion\.1
// A missing argument must not be the only outcome for a required option.
#include <getopt.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char p[] = "p", f[] = "-f", x[] = "42";
  char *args[] = {p, f, x, 0};
  int code = getopt(3, args, "+f:");
  __VERIFIER_assert(code != 'f' || !optarg || *optarg != '4');
}
