// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
__attribute__((constructor)) static void init(void) { reach_error(); }
int main(void) { return 0; }
