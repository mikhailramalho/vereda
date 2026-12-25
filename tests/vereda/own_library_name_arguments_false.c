// The program's own memchr takes one argument, not the library's three,
// and gives an index past the end.
// RUN: --property=valid-memsafety --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
long memchr(long a) { return a; }
int main(void) {
  char to[2];
  to[memchr(2)] = 0;
  return 0;
}
