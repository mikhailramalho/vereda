; Linked asctime_r has i8 ors; the program's proven i32 or must keep disjoint.
; RUN: --dump-ir-only
; EXPECT: define .* @asctime_r\(
; EXPECT: or i8 .*48
; EXPECT-NOT: or disjoint i8
; EXPECT: or disjoint i32

declare ptr @asctime_r(ptr, ptr)

define i32 @main(i32 %argc, ptr %argv) {
entry:
  %tm = alloca [9 x i32], align 4
  %buf = alloca [26 x i8], align 1
  store [9 x i32] zeroinitializer, ptr %tm
  %result = call ptr @asctime_r(ptr %tm, ptr %buf)
  %ch = load i8, ptr %result
  %wide = zext i8 %ch to i32
  %base = shl i32 %argc, 3
  %index = and i32 %wide, 7
  %ret = add i32 %base, %index
  ret i32 %ret
}
