// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: unwinding assertion loop
extern void __VERIFIER_assert(int);
int main(void) {
 unsigned long s = 1, q = 3;
 for (unsigned i = 0; i < 10; ++i)
   for (unsigned j = 0; j < 10; ++j) { s += q; q += s; }
 __VERIFIER_assert(s != 0);
 return 0;
}
