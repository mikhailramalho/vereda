// RUN: -m32 --property termination --unwind 1 -DFORM=0
// RUN: -m64 --property termination --unwind 1 -DFORM=0
// RUN: -m32 --property termination --unwind 1 -DFORM=1
// RUN: -m64 --property termination --unwind 1 -DFORM=1
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
#if FORM == 1
static unsigned long descend(unsigned long n);
static unsigned long forward(unsigned long n) { return descend(n); }
static unsigned long descend(unsigned long n) { return forward(n); }
#else
static unsigned long descend(unsigned long n) {
  if (n != 0)
    return descend(n - 2);
  return 0;
}
#endif
int main(void) { return (int)descend(3); }
