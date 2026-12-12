// RUN: -m32
// RUN: -m64
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The runtime supplies the null entry even beyond the first eight arguments.
extern void reach_error(void);
int main(int argc, char **argv) {
  if (argv[argc] != 0)
    reach_error();
  return 0;
}
