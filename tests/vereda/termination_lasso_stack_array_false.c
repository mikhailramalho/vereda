// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --incremental-bmc --max-k-step 8 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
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
