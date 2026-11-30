// RUN: --property-file %S/properties/valid-memcleanup.prp
// EXPECT: ^vereda\.py: unsupported property in \S*valid-memcleanup\.prp; supported: unreach-call, no-overflow, termination, valid-memsafety$
// EXPECT-NOT: ^VERIFICATION
// Vereda does not check memory cleanup yet, so it refuses the property.
int main(void) { return 0; }
