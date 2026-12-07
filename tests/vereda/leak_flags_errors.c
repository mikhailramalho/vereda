// RUN: -m32 --no-reachable-memory-leak
// RUN: -m32 --memory-leak-check --property valid-memcleanup
// RUN: -m32 --memory-leak-check --no-reachable-memory-leak --property valid-memsafety
// RUN: -m32 --memory-leak-check --property-file %S/properties/valid-memcleanup.prp
// RUN: -m64 --no-reachable-memory-leak
// RUN: -m64 --memory-leak-check --property valid-memcleanup
// RUN: -m64 --memory-leak-check --no-reachable-memory-leak --property valid-memsafety
// RUN: -m64 --memory-leak-check --property-file %S/properties/valid-memcleanup.prp
// EXPECT: vereda: .*require
// EXPECT-NOT: ^VERIFICATION
// Properties choose their checks; the reachability modifier also needs the leak flag.
int main(void) { return 0; }
