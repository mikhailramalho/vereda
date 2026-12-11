// String::from and vec![0; n] allocate through RawVecInner::try_allocate_in,
// whose bodyless result gave a false panic (#334).
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: no body for function
fn main() {
    let s = String::from("ab");
    let v = vec![0u8; 3];
    assert!(s.len() + v.len() == 5 && v[2] == 0);
}
