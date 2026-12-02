// RUN: --property-file %S/properties/no-data-race.prp
// EXPECT: ^vereda\.py: unsupported property in \S*no-data-race\.prp; supported: unreach-call, no-overflow, termination, valid-memsafety, valid-memcleanup$
// EXPECT-NOT: ^VERIFICATION
// Vereda does not check data races, so it refuses the property.
int main(void) { return 0; }
