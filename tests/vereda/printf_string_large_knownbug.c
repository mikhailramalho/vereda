// RUN: --unwind 2
// RUN: --unwind 2 -DPRECISION=1
// MODE: KNOWNBUG
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: ^VERIFICATION UNKNOWN
// A size above the native scan cap uses the incomplete plain-read fallback.
#include <stdio.h>
#include <string.h>
static char buf[64 * 1024 * 1024];
int main(void) {
  memset(buf, 'x', sizeof buf);
#ifdef PRECISION
  printf("%.67108864s", buf);
#else
  printf("%s", buf);
#endif
}
