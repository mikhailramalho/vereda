// RUN: -m32 --ub-uninit-check
// RUN: -m64 --ub-uninit-check
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assert(int);
static volatile unsigned a[4096] = {0x01020304, 2, [4095] = 7};
int main(void) {
  __VERIFIER_assert(a[0] == 0x01020304 && a[1] == 2);
  __VERIFIER_assert(a[2] == 0 && a[4094] == 0 && a[4095] == 7);
}
