// RUN: -m32 --property termination --unwind 1
// RUN: -m64 --property termination --unwind 1
// EXPECT: repeated loop-header state
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
void reset(unsigned *p) { *p = 100; }
void drain(unsigned *p) {
  while (*p > 0) {
    --*p;
    reset(p);
  }
}
int main(void) {
  unsigned a[2] = {7, 100};
  drain(&a[1]);
  return 0;
}
