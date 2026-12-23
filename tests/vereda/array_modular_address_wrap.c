// RUN: -m32 --unwind 1 --property unreach-call
// RUN: -m64 --unwind 1 --property unreach-call
// EXPECT: Summarised 1 array loop
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION SUCCESSFUL$

// Exercise modular address arithmetic under unreach-call, as in
// tile_preserve_wrap_false.
extern void reach_error(void);
unsigned a[4];
int main(void) {
  unsigned long period = (1ul << (8 * sizeof(unsigned long) - 3));
  for (unsigned long i = 0; i < period + 2; ++i) {
    if (i < period)
      a[2 * i] = i + 42;
    else
      a[2 * i] = a[2 * i];
    a[2 * i + 1] = a[2 * i + 1];
  }
  if (a[0] != 42)
    reach_error();
}
