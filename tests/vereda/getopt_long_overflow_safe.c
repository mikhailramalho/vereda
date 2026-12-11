// RUN: --property-file %S/properties/no-overflow.prp --unwind 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// With two arguments optind cannot become negative, let alone INT_MIN.
// The old external-call havoc invented an overflow in 2 - optind.
#include <getopt.h>

int main(void) {
  char program[] = "p", option[] = "-a";
  char *args[] = {program, option, 0};
  const struct option options[] = {{0, 0, 0, 0}};
  optind = 1;
  getopt_long(2, args, "a", options, 0);
  int index = optind;
  return 2 - index;
}
