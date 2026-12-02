// RUN: --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: \[main\.null-pointer-dereference\.\d+\] +line 7 +dereference failure: NULL pointer
// argv[argc] is null: reading the string it would point to fails.
int main(int argc, char **argv) {
  if (argc == 1)
    return argv[1][0];
  return 0;
}
