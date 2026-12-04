// Calling a data object is a dereference violation in SV-COMP mode.
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// EXPECT: Data object accessed with code type
int data;
int main(void) {
  ((void (*)(void))&data)();
}
