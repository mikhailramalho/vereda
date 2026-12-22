// RUN: -m32 --memory-leak-check --property-file %S/properties/valid-memcleanup.prp
// RUN: -m64 --memory-leak-check --property-file %S/properties/valid-memcleanup.prp
// RUN: -m32 --no-reachable-memory-leak
// RUN: -m64 --no-reachable-memory-leak
// EXPECT: vereda: .*require
// EXPECT-NOT: ^VERIFICATION
// The reachability modifier needs its leak flag.
int main(void) { return 0; }
