// RUN: --multi-property
// EXPECT: ^  FAILED       \[main\.null-pointer-dereference\.\d+\]  line 8  dereference failure: NULL pointer$
// EXPECT: ^VERIFICATION FAILED$
// The environment may be empty: envp[0] is then null (#863).
int main(int argc, char **argv, char **envp) {
  (void)argc;
  (void)argv;
  return envp[0][0];
}
