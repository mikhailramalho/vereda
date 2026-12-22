// RUN: -m32 --unwind 4 --termination --prune-const-writes
// RUN: -m64 --unwind 4 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
int main(void) {
  unsigned long x = 1;
  while (x != 0)
    x = (x & 1UL) ? x << (sizeof(x) * 8 - 1) : x >> (sizeof(x) * 8 - 1);
  return 0;
}
