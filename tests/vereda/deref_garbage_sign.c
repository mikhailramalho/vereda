// RUN: --unwind 3 --multi-property
// RUN: --unwind 3 --multi-property -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: invalid-pointer
// A loaded pointer moved past blanks and a sign, as atoi does: its object is
// a choice under the pointer's bits, which Memory::garbage folds through, so
// reading it raises no invalid-pointer check.
int main(int argc, char **argv) {
  if (argc < 2)
    return 0;
  char *p = argv[1];
  for (int k = 0; k < 2 && *p == ' '; ++k)
    ++p;
  if (*p == '-')
    ++p;
  return *p == '1';
}
