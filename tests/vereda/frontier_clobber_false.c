// RUN: -m32 --unwind 20 --property unreach-call
// RUN: -m64 --unwind 20 --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: unwinding assertion loop
extern void reach_error(void);
int a[16];
int main(void) {
  for (int i = 0; i < 16; ++i) {
    a[i] = i;
    if (i)
      a[i - 1] = -1;
  }
  if (a[0] != 0)
    reach_error();
}
