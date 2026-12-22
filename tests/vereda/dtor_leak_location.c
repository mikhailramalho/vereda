// RUN: -m32 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// RUN: -m64 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: file .*ctor-leak.c line 5 column 53 function main
#include <stdlib.h>
__attribute__((destructor)) static void d(void) {}
#line 5 "ctor-leak.c"
int main(void) { int *p = malloc(4); if (p) *p = 1; return 0; }
