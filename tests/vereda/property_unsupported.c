// RUN: --property-file %S/properties/unsupported.prp
// EXPECT: ^vereda\.py: unsupported property in \S*unsupported\.prp; supported: unreach-call, no-overflow, termination, valid-memsafety, valid-memcleanup, no-data-race$
// EXPECT-NOT: ^VERIFICATION
int main(void) { return 0; }
