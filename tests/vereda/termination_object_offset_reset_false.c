// RUN: -m32 --property-file %S/properties/termination.prp --max-k-step 3
// RUN: -m64 --property-file %S/properties/termination.prp --max-k-step 3
// EXPECT: ^(?:UNKNOWN|FALSE_TERMINATION)$
// EXPECT-NOT: ^TRUE$
// A compulsory access and an increment do not establish a recurrence when
// the cursor resets. Every access stays inside the array on the cycle.
__attribute__((noinline)) static void scan(char *base, unsigned *written) {
  char *p = base;
  while (*p != 42) {
    *written = 1;
    ++p;
    if (p == base + 2)
      p = base;
  }
}
int main(void) {
  char a[3] = {0, 0, 42};
  unsigned written = 0;
  scan(a, &written);
  return 0;
}
