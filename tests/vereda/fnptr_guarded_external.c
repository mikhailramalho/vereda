// A pointer loaded only to be called is not checked, as on main, so a
// call guarded by a test of another load of it reports nothing.
// RUN: --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: NULL pointer
extern int (*callback)(int);
int main(void) {
  if (callback)
    return callback(1) * 0;
  return 0;
}
