// RUN: --unwind 4
// EXPECT: dereference failure: accessed expired variable pointer
// EXPECT: ^VERIFICATION FAILED$
// The second iteration reads the first one's local, whose life ended with that iteration.
int *keep;
int main(void) {
  int s = 0;
  for (int i = 0; i < 2; i++) {
    int l = i;
    if (i)
      s += *keep;
    keep = &l;
  }
  return s - s;
}
