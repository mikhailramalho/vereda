// Two pushes give length 2: index 2 is out of bounds, and nothing else fails.
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: array bounds violated
// EXPECT-NOT: dereference failure: NULL pointer
fn main() {
    let mut v = Vec::new();
    v.push(1u8);
    v.push(2u8);
    assert!(v[2] == 1);
}
