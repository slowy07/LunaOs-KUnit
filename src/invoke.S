.intel_syntax noprefix
.text

# void LunaInvokeCore(void* function, CoreRegisters* registers)
# CoreRegisters layout: rax, rbx, rcx, rdx, rsi, rdi, r8, r9, r10, r11, rflags.
.globl LunaInvokeCore
.type LunaInvokeCore, @function
LunaInvokeCore:
  push rbx
  push r12
  push r13
  push r14
  push r15
  sub rsp, 16
  mov qword ptr [rsp], rdi
  mov qword ptr [rsp + 8], rsi

  mov r12, rdi
  mov r13, rsi
  mov rax, qword ptr [r13]
  mov rbx, qword ptr [r13 + 8]
  mov rcx, qword ptr [r13 + 16]
  mov rdx, qword ptr [r13 + 24]
  mov rsi, qword ptr [r13 + 32]
  mov rdi, qword ptr [r13 + 40]
  mov r8, qword ptr [r13 + 48]
  mov r9, qword ptr [r13 + 56]
  mov r10, qword ptr [r13 + 64]
  mov r11, qword ptr [r13 + 72]
  call r12

  pushfq
  pop r14
  mov r13, qword ptr [rsp + 8]
  mov qword ptr [r13], rax
  mov qword ptr [r13 + 8], rbx
  mov qword ptr [r13 + 16], rcx
  mov qword ptr [r13 + 24], rdx
  mov qword ptr [r13 + 32], rsi
  mov qword ptr [r13 + 40], rdi
  mov qword ptr [r13 + 48], r8
  mov qword ptr [r13 + 56], r9
  mov qword ptr [r13 + 64], r10
  mov qword ptr [r13 + 72], r11
  mov qword ptr [r13 + 80], r14

  add rsp, 16
  pop r15
  pop r14
  pop r13
  pop r12
  pop rbx
  ret
.size LunaInvokeCore, .-LunaInvokeCore

# Bresenham pixel callback: records (x=r8, y=r9) into C++-owned arrays.
.globl LunaPixelRecorder
.type LunaPixelRecorder, @function
LunaPixelRecorder:
  push rax
  push rdx
  mov rax, qword ptr [rip + luna_kunit_pixel_count]
  cmp rax, 256
  jae .Lpixel_done
  lea rdx, [rip + luna_kunit_pixel_x]
  mov qword ptr [rdx + rax * 8], r8
  lea rdx, [rip + luna_kunit_pixel_y]
  mov qword ptr [rdx + rax * 8], r9
  inc rax
  mov qword ptr [rip + luna_kunit_pixel_count], rax
.Lpixel_done:
  pop rdx
  pop rax
  ret
.size LunaPixelRecorder, .-LunaPixelRecorder

.section .note.GNU-stack,"",@progbits
