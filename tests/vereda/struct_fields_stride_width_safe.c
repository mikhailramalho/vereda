// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
// 12 bytes with 32-bit long, 24 bytes with 64-bit long.
struct entry { unsigned first; long value; unsigned tail; };
int main(void) {
  struct entry a[64];
  for (unsigned i = 0; i < 64; ++i) {
    a[i].first = i;
    a[i].value = 5 * i;
    a[i].tail = 9;
  }
  unsigned i = __VERIFIER_nondet_uint() & 63;
  a[i].value = 17;
  __VERIFIER_assert(a[i].first == i);
  __VERIFIER_assert(a[i].tail == 9);
  __VERIFIER_assert(a[i].value == 17);
}
