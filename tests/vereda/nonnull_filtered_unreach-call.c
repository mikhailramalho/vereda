// RUN: --property=unreach-call
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: null pointer passed as argument
#include <stdio.h>
extern void reach_error(void);
int main(void) { fclose(NULL); reach_error(); }
