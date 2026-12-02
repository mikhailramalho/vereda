// RUN: --unwind 6
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: \[length\.null-pointer-dereference\.\d+\] +line 9 +dereference failure: NULL pointer
// The same loop from a start that may be null fails at its first read.
extern char *get_name(void);
static unsigned length(const char *s) {
  unsigned n = 0;
  while (n < 4 &&
         s[n])
    ++n;
  return n;
}
int main(void) { return length(get_name()); }
