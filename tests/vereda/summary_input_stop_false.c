// RUN: -m32 --property unreach-call --witness -
// RUN: -m64 --property unreach-call --witness -
// EXPECT: Summarised
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: type: "function_return"
// EXPECT: type: "target"
// EXPECT-NOT: no witness
// Either check can fail first. The distance between them depends on n.
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n < 8 || n > 1000)
    return 0;
  for (unsigned i = 0;; ++i) {
    if (i == 200)
      reach_error();
    if (i == n)
      reach_error();
    if (i >= 300 + n)
      break;
  }
}
