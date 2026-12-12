// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
static int g;
__attribute__((constructor)) static void init(void) { g = 1; }
int main(int argc, char **argv) {
  if (g != 1 || argc < 1 || !argv || !argv[0] || (argc == 1 && argv[1]))
    reach_error();
  return 7;
}
