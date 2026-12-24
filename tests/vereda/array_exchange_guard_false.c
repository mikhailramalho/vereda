// RUN: -m32 --unwind 1
// RUN: -m64 --unwind 1
// EXPECT: Summarised 1 array loop
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$
extern void __VERIFIER_assert(int);

unsigned a[16];

int main(void) {
  for (unsigned i = 0; i < 8; ++i) {
    unsigned j = i & 1 ? i : 15 - i;
    a[j] = i + 1;
    if (i != 5)
      a[15 - j] = i + 2;
  }
  __VERIFIER_assert(a[10] != 0);
}
