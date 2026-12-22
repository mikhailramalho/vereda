// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A symbolic first byte can match before a definite match. The byte
// difference at the next position needs its full signed nine bits.
#include <assert.h>
#include <string.h>

extern unsigned char __VERIFIER_nondet_uchar(void);

int main(void) {
  unsigned char a[16384], b[16384];
  memset(a, 7, sizeof a);
  memset(b, 8, sizeof b);
  a[0] = __VERIFIER_nondet_uchar();
  b[0] = a[0];
  a[1] = 0;
  b[1] = 255;
  assert(memcmp(a, b, sizeof a) < 0);
  assert(memcmp(b, a, sizeof a) > 0);
  assert(memchr(a, 0, sizeof a) == a + (a[0] != 0));
}
