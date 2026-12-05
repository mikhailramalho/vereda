// Calls into data objects violate valid-deref on either data model.
// RUN: -m32
// RUN: -m64
// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: Data object accessed with code type
// EXPECT: main.assertion.1
// EXPECT: ^VERIFICATION FAILED$
int data;
int main(void) {
  int (*f)(void) = (int (*)(void))&data;
  return f();
}
