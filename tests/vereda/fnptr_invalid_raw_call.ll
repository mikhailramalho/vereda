; A raw indirect call without debug info still has a main property.
; EXPECT: main.assertion.1
; EXPECT: Data object accessed with code type
; EXPECT: ^VERIFICATION FAILED$
@data = global i32 0

define i32 @main() {
  %r = call i32 @data()
  ret i32 %r
}
