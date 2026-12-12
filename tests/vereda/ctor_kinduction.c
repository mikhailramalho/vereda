// RUN: -m32 --property=termination
// RUN: -m64 --property=termination
// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
static unsigned bound;
__attribute__((constructor)) static void init(void) { bound = 1000; }
int main(void) { unsigned i = 0; while (i < bound) ++i; if (i != 1000) reach_error(); return 0; }
