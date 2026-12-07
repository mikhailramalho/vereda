; RUN: --dump-ir-only
; EXPECT: ^tailrecurse:
; EXPECT: ^  %first = tail call i32 @fib\(i32 %left\)
; EXPECT: ^  %second = call i32 @fib\(i32 %right\)
; EXPECT: ^  %answer = add i32 %first, %second
; A rejected partial elimination preserves both calls and their original hints.
; The complete elimination of count must still be adopted in the same module.
target triple = "x86_64-unknown-linux-gnu"

define i32 @fib(i32 %n) {
entry:
  %base = icmp ult i32 %n, 2
  br i1 %base, label %done, label %recurse
done:
  ret i32 %n
recurse:
  %left = sub i32 %n, 1
  %first = tail call i32 @fib(i32 %left)
  %right = sub i32 %n, 2
  %second = call i32 @fib(i32 %right)
  %answer = add i32 %first, %second
  ret i32 %answer
}

define i32 @count(i32 %n) {
entry:
  %base = icmp eq i32 %n, 0
  br i1 %base, label %done, label %recurse
done:
  ret i32 0
recurse:
  %next = sub i32 %n, 1
  %result = call i32 @count(i32 %next)
  ret i32 %result
}

define i32 @main() {
  %c = call i32 @count(i32 2)
  %f = call i32 @fib(i32 8)
  %answer = add i32 %c, %f
  ret i32 %answer
}
