struct a {
 union {
   struct a *c;
 } d;
};


struct a Q[3];
struct a *b = &Q + 2;
int main() {
  (b++)->d.c;
}
// Imported from ESBMC regression/esbmc/github_159_postincrement
// EXPECT: ^VERIFICATION SUCCESSFUL$
// (b++)->d.c reads 8 bytes two arrays past Q, out of bounds in C (ASan reports a global-buffer-overflow READ at 11:12), which ESBMC does not report since the value is unused.
// MODE: FUTURE
// Vereda: verdict FAILED
