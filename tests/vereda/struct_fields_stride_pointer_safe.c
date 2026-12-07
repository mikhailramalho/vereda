// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
// Stride 76 on ILP32, 88 on LP64.
struct entry { unsigned tag; int *value; unsigned char padding[68]; };
int main(void) {
  int x = 7, y = 11;
  struct entry a[16];
  for (unsigned i = 0; i < 16; ++i) {
    a[i].tag = i;
    a[i].value = &y;
  }
  unsigned i = __VERIFIER_nondet_uint() & 15;
  a[i].value = &x;
  __VERIFIER_assert(a[i].tag == i);
  __VERIFIER_assert(*a[i].value == 7);
}
