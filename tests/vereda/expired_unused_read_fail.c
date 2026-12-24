// RUN: --unwind 4
// EXPECT: dereference failure: accessed expired variable pointer
// EXPECT: ^VERIFICATION FAILED$
// A local read after its block ended, where nothing uses the value read: the read is still checked.
int main(void) {
  int s = 0;
  int *p = 0;
  {
    int l = 1;
    p = &l;
  }
  s += *p;
  return s - s;
}
