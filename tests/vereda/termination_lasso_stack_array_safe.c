// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// RUN: -m32 --property termination --unwind 8 --ub-uninit-check
// RUN: -m64 --property termination --unwind 8 --ub-uninit-check
// RUN: -m64 --property termination --incremental-bmc --max-k-step 8
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
// The index repeats after two steps, but the second element reaches zero.
int main(void) {
  unsigned a[2];
  a[0] = 1;
  a[1] = 3;
  unsigned i = 0;
  while (a[i & 1]) {
    a[i & 1] = (a[i & 1] + i) & 3;
    i ^= 1;
  }
  return 0;
}
