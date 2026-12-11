// RUN: --property-file %S/properties/no-overflow.prp --unwind 5
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_OVERFLOW$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The real parser consumes -a, making optind == 2: this twin really overflows.
// A bounded index must not turn a real overflow into a successful proof.
#include <getopt.h>
#include <limits.h>

int main(void) {
  char program[] = "p", option[] = "-a";
  char *args[] = {program, option, 0};
  const struct option options[] = {{0, 0, 0, 0}};
  optind = 1;
  getopt_long_only(2, args, "a", options, 0);
  return INT_MAX + (optind - 1);
}
