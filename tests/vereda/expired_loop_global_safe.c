// RUN: --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Each iteration reads its own local through the global: every entry of the block makes a new live object.
int *keep;
int main(void) {
  int s = 0;
  for (int i = 0; i < 2; i++) {
    int l = i;
    keep = &l;
    s += *keep;
  }
  return s - 1;
}
