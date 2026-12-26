// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Summarised
// Adjacent trip counts both admit row transfers independently.
extern void reach_error(void);
unsigned a[2][256], b[2][257];
int main(void) {
  for (unsigned i = 0; i < 2; ++i) {
    for (unsigned j = 0; j < 256; ++j)
      a[i][j] = i + j;
    for (unsigned j = 0; j < 257; ++j)
      b[i][j] = i + j;
  }
  if (a[1][255] != 256 || b[1][256] != 257)
    reach_error();
}
