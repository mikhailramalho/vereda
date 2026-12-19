// RUN: -m32 --property termination --k-induction --max-k-step 32
// RUN: -m64 --property termination --k-induction --max-k-step 32
// EXPECT: ^TRUE$
// The trailing argument supplies the decrement. Ignoring it could create a spurious cycle.
#include <stdarg.h>

static int consume(int count, ...) {
  va_list args;
  va_start(args, count);
  int result = va_arg(args, int);
  va_end(args);
  return result;
}

int main(void) {
  int remaining = 3;
  while (remaining)
    remaining -= consume(1, 1);
  return 0;
}
