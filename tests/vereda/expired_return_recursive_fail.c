// RUN: -m64 --unwind 5 --property valid-memsafety
// RUN: -m32 --unwind 5 --property valid-memsafety
// RUN: --incremental-bmc --max-k-step 5 --property valid-memsafety
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: accessed expired variable pointer

__attribute__((noinline)) static unsigned char *recurse(int n) {
  unsigned char x;
  if (n) return recurse(n - 1);
  return &x;
}
int main(void) {
  unsigned char *p = 0;
  for (int i = 0; i < 2; ++i) p = recurse(2);
  return *(volatile unsigned char *)p;
}
