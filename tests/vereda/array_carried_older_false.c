// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
static unsigned values[20];
int main(void) {
  values[0] = 4;
  for (int i = 1; i < 20; ++i) {
    values[i] = values[i - 1] + 1;
    if (i == 9)
      values[i] += values[i - 2];
  }
  if (values[19] != 23)
    reach_error();
}
