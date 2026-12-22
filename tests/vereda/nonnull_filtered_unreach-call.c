// RUN: --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: null pointer passed as argument
#include <stdio.h>
extern void reach_error(void);
int main(void) { fclose(NULL); reach_error(); }
