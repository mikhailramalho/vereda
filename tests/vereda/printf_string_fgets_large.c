// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The symbolic NUL written by fgets bounds the read without scanning 64 KiB.
#include <stdio.h>
static char buf[65536];
int main(void) {
  if (fgets(buf, sizeof buf, stdin))
    printf("%s", buf);
}
