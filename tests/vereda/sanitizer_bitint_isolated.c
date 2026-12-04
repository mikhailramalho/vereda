// RUN: --ub-signed-overflow-check --multi-property
// EXPECT: FAILED +\[main\.arithmetic-overflow\.1\].*arithmetic overflow on add$
// EXPECT-NOT: __builtin_unreachable
// EXPECT: ^VERIFICATION FAILED$
int main(void) {
  _BitInt(7) b = 63;
  ++b;
  return 0;
}
