// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern void reach_error(void);
static int g;
static void handler(void) { g = 1; }
__attribute__((destructor(101))) static void last(void) { if (g != 1243) reach_error(); }
__attribute__((destructor(200))) static void third(void) { g = g * 10 + 3; }
__attribute__((destructor(200))) static void second(void) { g = g * 10 + 4; }
__attribute__((destructor(300))) static void first(void) { g = g * 10 + 2; }
int main(void) { atexit(handler); return 0; }
