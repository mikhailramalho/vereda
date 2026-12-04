// A pointer read only to be called may hold a function of another type,
// which runs all the same: the check reads it and finds code, not null.
// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: NULL pointer
int (*callback)(int);
static int two(int a, int b) { return a + b; }
int main(void) {
  callback = (int (*)(int))two;
  return callback(1) * 0;
}
