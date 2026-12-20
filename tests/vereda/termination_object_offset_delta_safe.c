// RUN: -m32 --property-file %S/properties/termination.prp --max-k-step 3 -DCASE=1
// RUN: -m64 --property-file %S/properties/termination.prp --max-k-step 3 -DCASE=1
// RUN: -m32 --property-file %S/properties/termination.prp --max-k-step 3 -DCASE=2
// RUN: -m64 --property-file %S/properties/termination.prp --max-k-step 3 -DCASE=2
// EXPECT: ^TRUE$
// EXPECT: Object-offset orbits and loop bounds prove termination
// EXPECT-NOT: A linear ranking
// The required access/window starts away from the header pointer itself.
__attribute__((noinline)) static void scan(char *p, unsigned *count) {
  for (;;) {
#if CASE == 1
    if (p[1] == 42) return;
    ++p;
#else
    if (p[5] == 42 || p[6] == 42) return;
    p += 2;
#endif
    ++*count;
  }
}
int main(void) {
  char a[24] = {0};
  unsigned count = 0;
  a[CASE == 1 ? 9 : 13] = 42;
  scan(a, &count);
  return count != (CASE == 1 ? 8 : 4);
}
