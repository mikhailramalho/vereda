// RUN: -m32 --property termination --unwind 110
// RUN: -m64 --property termination --unwind 110
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
// flag is also written through a byte pointer, so not every write to it is
// a whole-byte store of a Boolean that the audit can see: the load with its
// range promise is not admitted. The loop ends, since n grows on every turn.
extern int __VERIFIER_nondet_int(void);
_Bool flag;
unsigned char *alias = (unsigned char *)&flag;
int main(void) {
  unsigned n = 0;
  while (1) {
    *alias = (unsigned char)(n & 1u);
    n = n + (flag ? 1u : 2u);
    if (n > 100u) break;
  }
  return 0;
}
