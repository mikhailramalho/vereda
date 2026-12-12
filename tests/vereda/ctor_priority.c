// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
static int g;
__attribute__((constructor(300))) static void third(void) { g = g * 10 + 3; }
__attribute__((constructor(200))) static void second(void) { g = g * 10 + 2; }
__attribute__((constructor(200))) static void tie(void) { g = g * 10 + 4; }
__attribute__((constructor(101))) static void first(void) { g = 1; }
int main(void) { if (g != 1243) reach_error(); return 0; }
