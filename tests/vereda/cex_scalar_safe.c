// From #1777
// RUN: -m32 --ub-signed-overflow-check --max-k-step 2
// RUN: -m64 --ub-signed-overflow-check --max-k-step 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
int main(void) {
  int x = 300, prod = 2147482747;
  while (x > 0) {
    prod += 3;
    --x;
  }
  return 0;
}
