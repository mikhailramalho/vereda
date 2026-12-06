// RUN: --property-file %S/properties/termination.prp --max-k-step 3 -m64
// RUN: --property-file %S/properties/termination.prp --max-k-step 3 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// The destination is a pointer argument in the currently active function
// frame, not an LLVM alloca of that function.
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
static unsigned find(const int *a) {
 unsigned j=0; while(a[j]) ++j; return j;
}
static unsigned fill(int *a,unsigned n,const int *fixed) {
 unsigned s=0;for(unsigned i=0;i<n;++i){a[i&3]=(int)i;s+=find(fixed);}return s;
}
int main(void) {int a[4]={0},fixed[4]={1,2,0,3};return fill(a,__VERIFIER_nondet_uint(),fixed)+find(fixed);}
