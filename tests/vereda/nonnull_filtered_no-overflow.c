// RUN: --ub-signed-overflow-check --runtime-checks=false --ub-pointer-check=false --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: null pointer passed as argument
#include <stdio.h>
#include <limits.h>
extern void reach_error(void);
int main(void) { fclose(NULL); volatile int n = INT_MAX; int result = n + 1; reach_error(); return result; }
