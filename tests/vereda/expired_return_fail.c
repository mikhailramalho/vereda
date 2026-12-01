// EXPECT: ^  dereference failure: accessed expired variable pointer `s'$
// EXPECT: FAILED +\[main\.expired-pointer-dereference\.1\]  line 13
// EXPECT: ^VERIFICATION FAILED$
// A write through a pointer to a local of a function that returned.
int *g;
void f(void) {
  int s = 1;
  g = &s;
  *g = 2;
}
int main(void) {
  f();
  *g = 3;
  return 0;
}
