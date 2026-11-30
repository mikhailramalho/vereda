// RUN: --unwind 6
// RUN: -m32 --unwind 6
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A loop that advances a pointer from a start that is not null does not
// fail: s + k cannot be null, even for a pointer from outside the program,
// whose offset could otherwise wrap to null.
extern char *get_name(void);
static unsigned length(const char *s) {
  unsigned n = 0;
  while (n < 4 && s[n])
    ++n;
  return n;
}
int main(void) {
  char *s = get_name();
  if (!s)
    return 0;
  return length(s);
}
