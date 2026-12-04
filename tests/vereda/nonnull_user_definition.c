// EXPECT: ^VERIFICATION SUCCESSFUL$
int fclose(void *p) { return p == 0; }
int main(void) { return fclose(0); }
