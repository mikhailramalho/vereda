// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
int g;
__attribute__((constructor)) static void init(void) { g = 1; }
int main(void) { if (g == 1) reach_error(); return 0; }
