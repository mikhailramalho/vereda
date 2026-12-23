// RUN: -m32 --unwind 1
// RUN: -m64 --unwind 1
// EXPECT: Summarised 1 array loop
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assert(int);
unsigned short a[999];
int main(void) {
  a[820] = 123;
  for (unsigned i = 0; i < 333; ++i) {
    a[3*i+2] = 2*i;
    a[3*i+1] = a[3*i+1];
    a[3*i] = i+1;
  }
  __VERIFIER_assert(a[820] == 123 && a[819] == 274 && a[821] == 546);
}
