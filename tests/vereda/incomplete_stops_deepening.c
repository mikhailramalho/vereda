// RUN:
// RUN: --k-induction
// EXPECT: ^VERIFICATION UNKNOWN: incomplete: a string read with no end
// EXPECT-NOT: Checking bound k = 2
// A library coverage limit cannot be repaired by unwinding the later loop.
#include <stdio.h>
#include <string.h>
#ifdef VEREDA_NATIVE
static int __VERIFIER_nondet_int(void) { return 3; }
#else
extern int __VERIFIER_nondet_int(void);
#endif
int main(void) {
  // The zero is past the bytes searched and is not the object's last byte,
  // which would settle the read (string_read_terminator.c).
  char text[4099];
  memset(text, 'a', sizeof(text));
  text[sizeof(text)-2] = 0;
  puts(text);
  volatile int count = 0;
  int n = __VERIFIER_nondet_int();
  while (n > 0) { ++count; --n; }
  return 0;
}
