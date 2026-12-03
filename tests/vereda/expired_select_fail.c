// EXPECT: ^  dereference failure: accessed expired variable pointer `buf'$
// EXPECT: ^VERIFICATION FAILED$
// As expired_phi_fail, through a select of the local and null (#770).
extern const int T;
void use(long x) {}
int main(void) {
  long *data;
  {
    long buf[4];
    buf[0] = 5;
    data = T ? buf : 0;
  }
  use(*data);
  return 0;
}
const int T = 1;
