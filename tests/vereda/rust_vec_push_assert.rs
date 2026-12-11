// rust_vec_push.rs with a wrong assertion: the pushed value is read back.
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Rust panic
// EXPECT-NOT: dereference failure
fn main() {
    let mut v = Vec::new();
    v.push(1u8);
    assert!(v[0] == 2);
}
