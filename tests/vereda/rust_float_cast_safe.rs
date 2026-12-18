// A float `as` cast saturates (rustc emits llvm.fptosi.sat): NaN gives 0,
// out of range the nearest bound.
// EXPECT: ^VERIFICATION SUCCESSFUL$
unsafe extern "C" {
    safe fn __VERIFIER_nondet_float() -> f32;
}
fn main() {
    let x = __VERIFIER_nondet_float();
    let s = x as i8;
    let u = x as u8;
    if x.is_nan() {
        assert!(s == 0 && u == 0);
    }
    if x >= 300.0 {
        assert!(s == 127 && u == 255);
    }
    if x <= -1.0 {
        assert!(u == 0);
    }
}
