// RUN: -m32 --unwind 6
// RUN: -m64 --unwind 6
// EXPECT: ^VERIFICATION FAILED$
// The fast byte summary must retain the format string's read checks.
#include <stdio.h>
static const char format[2] = {'%', 'd'};
int main(void) {
  char buf[8];
  snprintf(buf, sizeof buf, format, 1);
}
