// RUN: --property-file %S/properties/valid-memsafety.prp --ub-pointer-check=false
// EXPECT: conflicts with --property valid-memsafety
// valid-memsafety needs the pointer checks.
int main(void) { return 0; }
