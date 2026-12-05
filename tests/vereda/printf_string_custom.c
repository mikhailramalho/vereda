// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A project function's printf-like name does not impose a string-read contract.
extern int project_printf(const char *, ...) __attribute__((const));
volatile int sink;
int main(void) {
  char not_a_string[1] = {'x'};
  sink = project_printf("%s", not_a_string);
}
