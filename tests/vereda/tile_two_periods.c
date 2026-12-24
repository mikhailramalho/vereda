// RUN: -m32 --unwind 1 --property unreach-call
// RUN: -m64 --unwind 1 --property unreach-call
// EXPECT: Summarised 1 array loop
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
unsigned a[9];

int main(void) {
  // The physical address wraps twice. Lane zero is replaced on the
  // first pass, then copied in lanes four and two. The odd lanes never
  // receive a replacement and must keep the incoming data.
  unsigned long period = 1ul << (sizeof(unsigned long) * 8 - 2);
  a[4] = 49;
  for (unsigned long i = 0; i <= period / 3; ++i) {
    a[6 * i + 3] = i + 42;
    a[6 * i + 4] = a[6 * i + 4];
    a[6 * i + 5] = a[6 * i + 5];
    a[6 * i + 6] = a[6 * i + 6];
    a[6 * i + 7] = a[6 * i + 7];
    a[6 * i + 8] = a[6 * i + 8];
  }
  if (a[3] != 42 || a[4] != 49)
    reach_error();
}
