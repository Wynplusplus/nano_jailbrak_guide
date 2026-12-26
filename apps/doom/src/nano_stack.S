@ nano_on_stack(fn, top): run fn on a private stack; the UI task's own is too small for Doom.
    .syntax unified
    .thumb
    .text
    .global nano_on_stack
    .type nano_on_stack, %function
    .thumb_func
nano_on_stack:
    push {r4, r5, r11, lr}
    mov r5, sp
    mov sp, r1
    blx r0
    mov sp, r5
    pop {r4, r5, r11, pc}
    .size nano_on_stack, .-nano_on_stack
