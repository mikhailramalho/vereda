// RUN: -m32 --k-induction --max-k-step 16
// RUN: -m64 --k-induction --max-k-step 16
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// y == c breaks on the iteration where count is 4. The candidates propose
// only c == count (one path changes y by 2), which the step assumes and
// learns; that equality must not hide the broken y == c.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);

int main(void) {
  unsigned c = 0;
  unsigned y = 0;
  unsigned count = 0;

  while (__VERIFIER_nondet_uint()) {
    c = c + 1;
    y = y + 1;
    if (count == 4)
      y = y + 1;
    count = count + 1;
  }

  __VERIFIER_assert(y == c);
  return 0;
}
