// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
__attribute__((constructor)) static void c(int argc, char **argv) {
  if (argc >= 1 && argv && argv[0]) reach_error();
}
int main(int argc, char **argv) { return 0; }
