
.syntax unified
.thumb
.thumb_func
.global gate
gate:
    push    {r0, r1, r2, r3}
    ldr     r0, lit_base
    ldr     r1, lit_len
    ldr     r2, lit_crc_word
    adds    r3, r0, r1
    ldr.w   ip, [r3]
    ldr     r3, lit_magic
    cmp     ip, r3
    bne     fallback
    adds    r3, r0, r1
    ldr.w   ip, [r3, #4]
    cmp     ip, r1
    bne     fallback
    ldr.w   ip, [r3, #8]
    cmp     ip, r2
    bne     fallback
    ldr.w   ip, [r3, #12]
    ldr     r3, lit_entry
    cmp     ip, r3
    bne     fallback
    movw    r3, #0xffff
    adds    r1, r0, r1
loop:
    cmp     r0, r1
    bhs     crc_done
    ldrb    ip, [r0], #1
    eor.w   ip, ip, r3, lsr #8
    eor.w   ip, ip, ip, lsr #4
    lsls    r3, r3, #8
    eor.w   r3, r3, ip
    eor.w   r3, r3, ip, lsl #5
    eor.w   r3, r3, ip, lsl #12
    uxth    r3, r3
    b       loop
crc_done:
    uxth    r2, r2
    cmp     r3, r2
    bne     fallback
    ldr.w   ip, lit_entry
    pop     {r0, r1, r2, r3}
    bx      ip
fallback:
    ldr.w   ip, lit_fallback
    pop     {r0, r1, r2, r3}
    bx      ip
    nop

.balign 4
lit_magic:     .word 0x41564F4E
lit_base:      .word 0x00DA4000
lit_len:       .word 0x0003CE24
lit_crc_word:  .word 0x670598FA
lit_entry:     .word 0x00DA4001
lit_fallback:  .word 0x00D0DAE1
