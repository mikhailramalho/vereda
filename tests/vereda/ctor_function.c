// RUN: -m32 --entry=chosen --property-file %S/properties/ctor-chosen.prp
// RUN: -m64 --entry=chosen --property-file %S/properties/ctor-chosen.prp
// RUN: -m32 --function=chosen --property-file %S/properties/ctor-chosen.prp
// RUN: -m64 --function=chosen --property-file %S/properties/ctor-chosen.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Walking chosen
extern void reach_error(void);
static int g;
__attribute__((constructor)) static void init(void) { g = 1; }
int chosen(void) { if (g) reach_error(); return 0; }
int main(void) { if (!g) reach_error(); return 0; }
