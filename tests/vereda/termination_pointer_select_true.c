// RUN: --property-file %S/properties/termination.prp --max-k-step 3 -m64
// RUN: --property-file %S/properties/termination.prp --max-k-step 3 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// The chosen destination varies per iteration, but both possible heap roots
// are invariant and must be placed.
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
static unsigned find(const int *a) {
 unsigned j=0; while(a[j]) ++j; return j;
}
int main(void) {
 int *a=calloc(4,sizeof(int)),*b=calloc(4,sizeof(int));if(!a||!b)return 0;
 int fixed[4]={1,2,0,3};unsigned n=__VERIFIER_nondet_uint(),s=0;
 for(unsigned i=0;i<n;++i){(i&1?b:a)[i&3]=(int)i;s+=find(fixed);}
 s+=find(fixed);free(a);free(b);return s;
}
