// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// EXPECT-NOT: no body for function
// glibc's extern inline gnu_inline definitions emit no function either;
// without the body, twice() returns any value and the error is reached.
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
extern __inline __attribute__((__gnu_inline__)) int twice(int x) { return 2 * x; }
int main(void) {
  if (twice(__VERIFIER_nondet_int()) == 7)
    reach_error();
  return 0;
}
