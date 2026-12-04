// RUN: --ub-pointer-check=false
// RUN: --ub-pointer-check=true --ub-pointer-check=false
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: null pointer passed as argument
#include <stdio.h>
int main(void) { return fclose(NULL); }
