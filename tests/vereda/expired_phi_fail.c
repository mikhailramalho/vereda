// EXPECT: ^  dereference failure: accessed expired variable pointer `buf'$
// EXPECT: FAILED +\[main\.expired-pointer-dereference\.1\]  line 16
// EXPECT: ^VERIFICATION FAILED$
// A local read after its block ended, through a pointer that is null on the
// other branch (#770): until the constant condition folds, the read goes
// through a phi of the local and null.
extern const int T;
void use(long x) {}
int main(void) {
  long *data = 0;
  if (T) {
    long buf[4];
    buf[0] = 5;
    data = buf;
  }
  use(*data);
  return 0;
}
const int T = 1;
