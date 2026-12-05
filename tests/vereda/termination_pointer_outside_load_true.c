// RUN: --property-file %S/properties/termination.prp --max-k-step 3 -m64
// RUN: --property-file %S/properties/termination.prp --max-k-step 3 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// The volatile pointer load executes before the loop: its SSA value stays
// fixed even though its source is memory.
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
static unsigned find(const int *a) {
 unsigned j=0; while(a[j]) ++j; return j;
}
static int *volatile saved;
int main(void) {
 int *a=calloc(4,sizeof(int));if(!a)return 0;saved=a;int *p=saved;
 int fixed[4]={1,2,0,3};unsigned n=__VERIFIER_nondet_uint(),s=0;
 for(unsigned i=0;i<n;++i){p[i&3]=(int)i;s+=find(fixed);}
 s+=find(fixed);free(a);return s;
}
