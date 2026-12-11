// RUN: --unwind 2
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: an exec array of strings whose extent
// main's argv holds argc entries and a null one, but only the first eight
// are modelled (#632), so an exec call cannot read it to its end exactly
// and the run ends UNKNOWN rather than skip the read (#1467).
#include <unistd.h>

int main(int argc, char **argv) {
  execv("/nonexistent-vereda", argv);
  return 0;
}
