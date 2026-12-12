// EXPECT: ^VERIFICATION FAILED$
int printf(const char *, ...);
int main(void) {
  char s[1] = {'#'};
  int (*fp)(const char *, ...) = printf;
  fp(s);
  return 0;
}
