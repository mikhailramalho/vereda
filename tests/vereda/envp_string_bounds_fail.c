// RUN: -m64 --multi-property
// RUN: -m32 --multi-property
// EXPECT: ^  FAILED       \[main\.array-bounds-violated\.\d+\]  line 12  dereference failure: array bounds violated$
// EXPECT: ^VERIFICATION FAILED$
// envp's strings are objects that end at their NUL too, so a read past a
// short one is out of bounds (#863).
int main(int argc, char **argv, char **envp) {
  (void)argc;
  (void)argv;
  if (!envp[0] || envp[0][0] == 0)
    return 0;
  return envp[0][2];
}
