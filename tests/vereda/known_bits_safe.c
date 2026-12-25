// Each pass leaves some bits known: a bit set by OR, the low bits of a scaled
// sum, those both arms of a choice share. They decide the assertions as the
// terms are built, once the loop is unrolled.
// RUN: --unwind 5
// RUN: --unwind 5 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned set = 0, field = 0, tail = 0, word = 0;
  unsigned char bytes[4];
  for (int i = 0; i < 3; ++i) {
    unsigned x = __VERIFIER_nondet_uint();
    set = (set ^ x) | 0x10;
    field = 8 * (field + x) + 4;
    tail = x & 1 ? 16 * x + 3 : 32 * tail + 7;
    word = 8 * x + (field & 7);
    bytes[i] = 4 * x + 1;
  }
  assert((set & 0xff) != 0);
  assert(field % 8 == 4 && field != 8 * tail);
  assert((tail & 3) == 3);
  assert(word % 8 == field % 8);
  assert((bytes[0] + bytes[1] + bytes[2]) % 4 == 3);
  return 0;
}
