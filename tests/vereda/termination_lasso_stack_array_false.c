// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// RUN: -m32 --property termination --unwind 8 --ub-uninit-check
// RUN: -m64 --property termination --unwind 8 --ub-uninit-check
// RUN: -m64 --property termination --incremental-bmc --max-k-step 8
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// Both elements stay odd. The whole state repeats after four steps.
int main(void) {
  unsigned a[2];
  a[0] = 1;
  a[1] = 3;
  unsigned i = 0;
  while (a[i & 1]) {
    a[i & 1] = (a[i & 1] + 2u) & 3;
    i ^= 1;
  }
  return 0;
}
