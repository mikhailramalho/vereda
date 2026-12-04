// RUN: --unwind 2 --multi-property
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: invalid-pointer
// argv's entries, also those past the modelled ones, are pointers the
// runtime wrote, not bytes nothing wrote: reading through one raises no
// invalid-pointer check.
extern int __VERIFIER_nondet_int(void);
int main(int argc, char **argv) {
  int i = __VERIFIER_nondet_int();
  if (i > 0 && i < argc && argv[i])
    return argv[i][0] == 'A';
  return 0;
}
