// EXPECT: ^VERIFICATION FAILED$
// An opaque result must not turn an invalid memory access into a proof.
int main(void) {
  char *p = __builtin_return_address(0);
  *(volatile char *)p = 1;
}
