// RUN: -m32 --property termination --unwind 4
// RUN: -m64 --property termination --unwind 4
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// The callee's nsw add never overflows; the state recurs after it returns.
int level;
static void rise(void) {
  if (level < 2)
    level = level + 1;
}
int main(void) {
  while (1) {
    rise();
    level = 0;
  }
}
