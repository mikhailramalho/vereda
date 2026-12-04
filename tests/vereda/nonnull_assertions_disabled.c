// RUN: --no-assertions
// RUN: --no-assertions --ub-pointer-check=false --ub-pointer-check=true
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: null pointer passed as argument
#include <stdio.h>
int main(void) { return fclose(NULL); }
