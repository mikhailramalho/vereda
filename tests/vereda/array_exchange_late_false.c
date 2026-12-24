// RUN: -m32 --unwind 10
// RUN: -m64 --unwind 10
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$
extern void __VERIFIER_assert(int);

unsigned a[16];

int main(void) {
  for (unsigned i = 0; i < 8; ++i) {
    unsigned j = i & 1 ? i : 15 - i;
    a[j] = i;
    // The first two iterations hide an overwrite of cell zero.
    a[i == 6 ? 0 : 15 - j] = i + 20;
  }
  __VERIFIER_assert(a[0] == 20);
}
