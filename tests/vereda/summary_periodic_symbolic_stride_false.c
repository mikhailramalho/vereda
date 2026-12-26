// RUN: -m32 --property unreach-call --witness -
// RUN: -m64 --property unreach-call --witness -
// EXPECT: type: "function_return"
// EXPECT: type: "target"
// EXPECT: Summarised
// EXPECT: ^VERIFICATION FAILED$
// The stride is selected before extension in the update and after
// extension in the closed form. The visit-index products cancel.
extern unsigned char __VERIFIER_nondet_uchar(void);
extern void reach_error(void);
int main(void) {
  unsigned char n = __VERIFIER_nondet_uchar(), x = __VERIFIER_nondet_uchar();
  if (n >= 16 || x >= 4)
    return 0;
  if (!n)
    n = 1;
  unsigned short i = x, j = n + x;
  for (;;) {
    --i;
    j += n;
    if (j != i && (i & 15) > n)
      reach_error();
  }
}
