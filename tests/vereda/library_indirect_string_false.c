// EXPECT: ^VERIFICATION FAILED$
int puts(const char *);
int main(void) {
  char s[1] = {'#'};
  int (*fp)(const char *) = puts;
  fp(s);
  return 0;
}
