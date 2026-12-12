// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
__attribute__((constructor)) static void c(int argc, char **argv, char **envp) {
  if (argc < 1 || !argv || !argv[0] || !envp) reach_error();
}
int main(void) { return 0; }
