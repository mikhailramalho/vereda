; RUN: -m32 --property termination --max-k-step 1
; RUN: -m64 --property termination --max-k-step 1
; EXPECT: ^TRUE$
; The counter decreases by successive members of a nine-element rotation.
; Keep the byte operands unpromoted so the proof is inexpensive.
declare i8 @__VERIFIER_nondet_uchar()
define i32 @main() {
entry:
  %start = call i8 @__VERIFIER_nondet_uchar()
  br label %head
head:
  %x = phi i8 [%start, %entry], [%next, %body]
  %a = phi i8 [2, %entry], [%a1, %body]
  %b = phi i8 [3, %entry], [%b1, %body]
  %c = phi i8 [4, %entry], [%c1, %body]
  %d = phi i8 [5, %entry], [%d1, %body]
  %e = phi i8 [6, %entry], [%e1, %body]
  %f = phi i8 [7, %entry], [%f1, %body]
  %g = phi i8 [8, %entry], [%g1, %body]
  %h = phi i8 [9, %entry], [%h1, %body]
  %i = phi i8 [10, %entry], [%i1, %body]
  %test = icmp sge i8 %x, 0
  br i1 %test, label %body, label %exit
body:
  %next = sub i8 %x, %a
  %a1 = add i8 %b, 1
  %b1 = add i8 %c, 1
  %c1 = add i8 %d, 1
  %d1 = add i8 %e, 1
  %e1 = add i8 %f, 1
  %f1 = add i8 %g, 1
  %g1 = add i8 %h, 1
  %h1 = add i8 %i, 1
  %i1 = add i8 %a, 1
  br label %head
exit:
  ret i32 0
}
