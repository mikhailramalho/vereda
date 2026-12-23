// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
static unsigned a[12];
int main(void) {
  for (unsigned i = 1; i < 12; ++i)
    if (i != 7)
      a[i] = a[i - 1] + 1;
  if (a[11] != 11)
    reach_error();
}
