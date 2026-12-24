// The copies rustc makes of packed structs claim no alignment on the packed
// side: a move, a transmute to and from an aligned array, a read of a packed
// member and read_unaligned (#2599). A misaligned read through a raw pointer
// fails rustc's own check here; alignment_memcpy_false_64.ll has the copy of
// a module built without that check.
// RUN: --ub-alignment-check
// EXPECT: ^VERIFICATION SUCCESSFUL$
#[derive(Clone, Copy)]
#[repr(packed)]
struct P { x: u8, s: [u32; 3] }
#[derive(Clone, Copy)]
#[repr(packed)]
struct S { a: u32, b: u32, c: u32 }
fn main() {
    let p = P { x: 1, s: [2, 3, 4] };
    let q = p;
    let member = q.s;
    let packed: S = unsafe { std::mem::transmute(member) };
    let array: [u32; 3] = unsafe { std::mem::transmute(packed) };
    let raw = unsafe { (&raw const q.s).read_unaligned() };
    let aligned = unsafe { *(&raw const raw) };
    assert!(array[2] == 4 && aligned[0] == 2 && p.x == 1);
}
