// Vec<i32>::push instantiates grow_one in the program, which calls the shared
// RawVecInner::grow_amortized; rustc reuses the instance of whichever sysroot
// crate needed it first (gimli), so that crate's bitcode is linked too.
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: no body for function
fn main() {
    let mut v = Vec::new();
    v.push(7i32);
    v.push(8i32);
    assert!(v[0] + v[1] == 15);
}
