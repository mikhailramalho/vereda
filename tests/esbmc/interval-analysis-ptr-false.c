int main()
{
 int a,*q;
 a = 1;
 q = &a;
 *q = 2;
 __VERIFIER_assert(a != 2);
}
// Imported from ESBMC regression/esbmc/interval-analysis-ptr-false
// EXPECT: ^VERIFICATION FAILED$
