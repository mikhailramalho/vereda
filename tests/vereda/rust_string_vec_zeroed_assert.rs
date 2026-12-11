// rust_string_vec_zeroed.rs with a wrong length.
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Rust panic
fn main() {
    let s = String::from("ab");
    let v = vec![0u8; 3];
    assert!(s.len() + v.len() == 6);
}
