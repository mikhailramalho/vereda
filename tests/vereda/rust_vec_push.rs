// Vec::push grows through RawVec::grow_one, which the program's IR only
// declares: its body comes from the alloc crate's bitcode. Left bodyless, the
// vector kept its dangling pointer and the write through it failed (#1091).
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: no body for function .*grow
fn main() {
    let mut v = Vec::new();
    v.push(1u8);
    assert!(v[0] == 1);
}
