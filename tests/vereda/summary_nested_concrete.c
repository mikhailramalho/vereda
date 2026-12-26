// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call --k-induction
// RUN: -m64 --property unreach-call
// EXPECT: Summarised
// EXPECT: Checking bound k = 1$
// EXPECT-NOT: Bound 1 too small
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Every store is concrete. A symbolic index for each row used to
// exhaust the folding allowance while the outer loop was still live.
extern void reach_error(void);
unsigned a[1000][4];

int main(void) {
  unsigned i = 0;
  for (;;) {
    unsigned j = 0;
    do {
      a[i][j] = i + j;
    } while (++j < 4);
    if (++i == 1000)
      break;
  }
  if (a[999][3] != 1002 || a[0][1] != 1)
    reach_error();
}
