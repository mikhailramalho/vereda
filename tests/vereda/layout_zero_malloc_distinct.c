// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
void reach_error(void) { __builtin_abort(); }
int main(void) { void *a = malloc(0), *b = malloc(0), *c = malloc(1); if ((a && b && a == b) || (a && c && a == c) || (b && c && b == c)) reach_error(); free(a); free(b); free(c); return 0; }
