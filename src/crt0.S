.section .pretext
.align 2
.global initialize
initialize:
 mov.l r8,@-r15
 mov.l r9,@-r15
 mov.l r10,@-r15
 mov.l r11,@-r15
 mov.l r12,@-r15
 mov.l r13,@-r15
 mov.l r14,@-r15
 sts.l pr,@-r15
 mov r15,r8
 mov r4,r9
 mov r5,r10
 mov.l .bss_start,r1
 mov.l .bss_end,r2
 mov #0,r3
.Lzero:
 cmp/hs r2,r1
 bt .Lrun
 mov.l r3,@r1
 bra .Lzero
 add #4,r1
.Lrun:
 mov.l .stack_top,r15
 mov r9,r4
 mov r10,r5
 mov.l .main,r0
 jsr @r0
 nop
 mov r8,r15
 lds.l @r15+,pr
 mov.l @r15+,r14
 mov.l @r15+,r13
 mov.l @r15+,r12
 mov.l @r15+,r11
 mov.l @r15+,r10
 mov.l @r15+,r9
 mov.l @r15+,r8
 rts
 nop
.align 2
.bss_start: .long _bss_start
.bss_end: .long _bss_end
.stack_top: .long _stack_top
.main: .long _main
