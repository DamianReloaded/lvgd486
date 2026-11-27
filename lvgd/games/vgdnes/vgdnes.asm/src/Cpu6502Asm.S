
.text
.code32

.globl Cpu6502NativeExecute
.type Cpu6502NativeExecute, @function

# Cpu6502NativeState offsets:
#   0  = memory
#   4  = pc
#   8  = a
#   9  = x
#   10 = y
#   11 = sp
#   12 = p
#   13 = cycles
#   14 = padding
#   16 = ioContext
#   20 = ioReadHandler
#   24 = ioWriteHandler
#   28 = irqPending pointer
#   32 = nmiPending pointer

.equ FLAG_C, 0x01
.equ FLAG_Z, 0x02
.equ FLAG_I, 0x04
.equ FLAG_D, 0x08
.equ FLAG_B, 0x10
.equ FLAG_U, 0x20
.equ FLAG_V, 0x40
.equ FLAG_N, 0x80

# ------------------------------------------------------------
# Inline zero and negative flag updates
#
# Input: 8-bit result in the supplied register.
# Preserves the supplied register and all other CPU registers.
# ------------------------------------------------------------

.macro SET_ZN source
    andb $~(FLAG_Z | FLAG_N), %dh
    testb \source, \source
    jnz .Lset_zn_nonzero\@
    orb $FLAG_Z, %dh
.Lset_zn_nonzero\@:
    testb $0x80, \source
    jz .Lset_zn_done\@
    orb $FLAG_N, %dh
.Lset_zn_done\@:
.endm

# ------------------------------------------------------------
# Addressing macros
#
# Result: EAX = effective address.
# PC:     ESI advances past the addressing operand.
#
# Indexed absolute and indirect-Y macros branch to their
# supplied label when the effective address crosses a page.
# ------------------------------------------------------------

.macro READ_IMMEDIATE
    movzbl (%ebp,%esi), %eax
    incw %si
.endm

.macro FETCH_BYTE
    movzbl (%ebp,%esi), %eax
    incw %si
.endm

.macro FETCH_WORD
    movzbl (%ebp,%esi), %eax
    incw %si
    movb (%ebp,%esi), %ah
    incw %si
.endm

.macro ADDRESS_IMMEDIATE
    incw %si
.endm

.macro ADDRESS_ZERO
    FETCH_BYTE
.endm

.macro ADDRESS_ZERO_X
    FETCH_BYTE
    addb %cl, %al
.endm

.macro ADDRESS_ZERO_Y
    FETCH_BYTE
    addb %ch, %al
.endm

.macro ADDRESS_ABSOLUTE
    FETCH_WORD
.endm

.macro ADDRESS_ABSOLUTE_X crossLabel
    FETCH_WORD
    addb %cl, %al
    jnc .Labsx_no_cross\@
    incb %ah
    jmp \crossLabel
.Labsx_no_cross\@:
.endm

.macro ADDRESS_ABSOLUTE_Y crossLabel
    FETCH_WORD
    addb %ch, %al
    jnc .Labsy_no_cross\@
    incb %ah
    jmp \crossLabel
.Labsy_no_cross\@:
.endm

.macro ADDRESS_RELATIVE
    movsbl (%ebp,%esi), %eax
    incw %si
.endm

# NMOS JMP indirect page-wrap behavior.

.macro ADDRESS_INDIRECT
    FETCH_WORD
    pushl %eax
    movzbl (%ebp,%eax), %eax
    pushl %eax
    movl 4(%esp), %eax
    incb %al
    movzbl (%ebp,%eax), %eax
    shll $8, %eax
    orl (%esp), %eax
    addl $8, %esp
.endm

# Zero-page pointer high-byte access wraps at FF.

.macro ADDRESS_INDIRECT_X
    FETCH_BYTE
    addb %cl, %al
    pushl %eax
    movzbl (%ebp,%eax), %eax
    pushl %eax
    movl 4(%esp), %eax
    incb %al
    movzbl (%ebp,%eax), %eax
    shll $8, %eax
    orl (%esp), %eax
    addl $8, %esp
.endm

.macro ADDRESS_INDIRECT_Y crossLabel
    FETCH_BYTE
    pushl %eax
    movzbl (%ebp,%eax), %eax
    pushl %eax
    movl 4(%esp), %eax
    incb %al
    movzbl (%ebp,%eax), %eax
    shll $8, %eax
    orl (%esp), %eax
    addl $8, %esp

    addb %ch, %al
    jnc .Lindy_no_cross\@
    incb %ah
    jmp \crossLabel
.Lindy_no_cross\@:
.endm

# ------------------------------------------------------------
# Memory read
#
# Input:  EAX = 16-bit effective address.
# Output: AL  = byte read.
#
# ReadData callback range: $2000-$4017.
# Callback false means backing-memory fallback.
#
# ECX and EDX are preserved across callback invocation.
# ------------------------------------------------------------

.macro READ_MEMORY
    cmpl $0x2000, %eax
    jb .Lread_direct\@

    cmpl $0x3FFF, %eax
    jbe .Lread_callback\@

    cmpl $0x4016, %eax
    jb .Lread_direct\@

    cmpl $0x4017, %eax
    ja .Lread_direct\@

.Lread_callback\@:
    cmpl $0, 20(%edi)
    je .Lread_direct\@

    pushl %ecx
    pushl %edx
    pushl %eax
    subl $4, %esp

    leal (%esp), %eax
    pushl %eax
    movl 8(%esp), %eax
    movzwl %ax, %eax
    pushl %eax
    pushl 16(%edi)
    call *20(%edi)
    addl $12, %esp

    testb %al, %al
    jz .Lread_fallback\@

    movzbl (%esp), %eax
    jmp .Lread_cleanup\@

.Lread_fallback\@:
    movl 4(%esp), %eax
    movzbl (%ebp,%eax), %eax

.Lread_cleanup\@:
    addl $8, %esp
    popl %edx
    popl %ecx
    jmp .Lread_done\@

.Lread_direct\@:
    movzbl (%ebp,%eax), %eax

.Lread_done\@:
.endm

# ------------------------------------------------------------
# Memory write
#
# Input: EAX = 16-bit effective address.
#        source = register containing byte to write.
#
# WriteData callback ranges:
#   $2000-$4017
#   $6000-$FFFF
#
# Callback false means backing-memory fallback.
#
# ECX and EDX are preserved across callback invocation.
# ------------------------------------------------------------

.macro WRITE_MEMORY source
    cmpl $0x2000, %eax
    jb .Lwrite_direct\@

    cmpl $0x3FFF, %eax
    jbe .Lwrite_callback\@

    cmpl $0x4014, %eax
    je .Lwrite_callback\@

    cmpl $0x4016, %eax
    je .Lwrite_callback\@

    cmpl $0x6000, %eax
    jb .Lwrite_direct\@

.Lwrite_callback\@:
    cmpl $0, 24(%edi)
    je .Lwrite_direct\@

    pushl %ecx
    pushl %edx
    pushl %eax
    subl $4, %esp

    movb \source, (%esp)

    movzbl \source, %eax
    pushl %eax

    movl 8(%esp), %eax
    movzwl %ax, %eax
    pushl %eax

    pushl 16(%edi)
    call *24(%edi)
    addl $12, %esp

    testb %al, %al
    jnz .Lwrite_cleanup\@

    movl 4(%esp), %eax
    movb (%esp), %dl
    movb %dl, (%ebp,%eax)

.Lwrite_cleanup\@:
    addl $4, %esp
    popl %eax
    popl %edx
    popl %ecx
    jmp .Lwrite_done\@

.Lwrite_direct\@:
    movb \source, (%ebp,%eax)

.Lwrite_done\@:
.endm

# ------------------------------------------------------------
# Stack operations
#
# Stack page: $0100-$01FF
# BH = stack pointer.
# Stack pointer wraps naturally at 8 bits.
# ------------------------------------------------------------

.macro STACK_PUSH source
    movzbl %bh, %eax
    addl $0x100, %eax
    movb \source, (%ebp,%eax)
    decb %bh
.endm

.macro STACK_POP
    incb %bh
    movzbl %bh, %eax
    addl $0x100, %eax
    movb (%ebp,%eax), %al
.endm

Cpu6502NativeExecute:
    pushl %ebp
    pushl %edi
    pushl %esi
    pushl %ebx

    # Reserve a stack-local cycle counter.
    subl $4, %esp

    # Arguments are now at ESP+24 and ESP+28.
    movl 24(%esp), %edi
    movl 28(%esp), %eax
    movl %eax, (%esp)

    movl 0(%edi), %ebp
    movzwl 4(%edi), %esi

    movb 8(%edi), %bl
    movb 11(%edi), %bh
    movb 9(%edi), %cl
    movb 10(%edi), %ch
    movb 12(%edi), %dh

    movb $0, 13(%edi)
    xorl %eax, %eax

.Lnative_loop:
    subl %eax, (%esp)
    jle .Lnative_budget_exit

    movl 32(%edi), %eax
    cmpb $0, (%eax)
    je .Lnative_check_irq

    movb $0, (%eax)

    movzwl %si, %eax
    shrl $8, %eax
    movb %al, %dl
    STACK_PUSH %dl

    movzwl %si, %eax
    movb %al, %dl
    STACK_PUSH %dl

    movb %dh, %dl
    andb $~FLAG_B, %dl
    orb $FLAG_U, %dl
    STACK_PUSH %dl

    orb $FLAG_I, %dh

    movzbl 0xFFFA(%ebp), %eax
    movb 0xFFFB(%ebp), %ah
    movw %ax, %si

    movl $7, %eax
    jmp .Lnative_loop

.Lnative_check_irq:
    testb $FLAG_I, %dh
    jnz .Lnative_fetch

    movl 28(%edi), %eax
    cmpb $0, (%eax)
    je .Lnative_fetch

    movb $0, (%eax)

    movzwl %si, %eax
    shrl $8, %eax
    movb %al, %dl
    STACK_PUSH %dl

    movzwl %si, %eax
    movb %al, %dl
    STACK_PUSH %dl

    movb %dh, %dl
    andb $~FLAG_B, %dl
    orb $FLAG_U, %dl
    STACK_PUSH %dl

    orb $FLAG_I, %dh

    movzbl 0xFFFE(%ebp), %eax
    movb 0xFFFF(%ebp), %ah
    movw %ax, %si

    movl $7, %eax
    jmp .Lnative_loop

.Lnative_fetch:
    movzbl (%ebp,%esi), %eax
    incw %si
    jmp *.Lopcode_table(,%eax,4)

# ------------------------------------------------------------
# Phase 2: NOP instructions
# ------------------------------------------------------------

.Lop_nop:
    movl $2, %eax
    jmp .Lnative_loop

.Lop_nop_imm:
    ADDRESS_IMMEDIATE
    movl $2, %eax
    jmp .Lnative_loop

.Lop_nop_zp:
    ADDRESS_ZERO
    movl $3, %eax
    jmp .Lnative_loop

.Lop_nop_zpx:
    ADDRESS_ZERO_X
    movl $4, %eax
    jmp .Lnative_loop

.Lop_nop_abs:
    ADDRESS_ABSOLUTE
    movl $4, %eax
    jmp .Lnative_loop

.Lop_nop_absx:
    ADDRESS_ABSOLUTE_X .Lop_nop_absx_cross
    movl $4, %eax
    jmp .Lnative_loop

.Lop_nop_absx_cross:
    movl $5, %eax
    jmp .Lnative_loop


# ------------------------------------------------------------
# Phase 3: Flag instructions
# ------------------------------------------------------------

.Lop_clc:
    andb $~FLAG_C, %dh
    movl $2, %eax
    jmp .Lnative_loop

.Lop_sec:
    orb $FLAG_C, %dh
    movl $2, %eax
    jmp .Lnative_loop

.Lop_cli:
    andb $~FLAG_I, %dh
    movl $2, %eax
    jmp .Lnative_loop

.Lop_sei:
    orb $FLAG_I, %dh
    movl $2, %eax
    jmp .Lnative_loop

.Lop_cld:
    andb $~FLAG_D, %dh
    movl $2, %eax
    jmp .Lnative_loop

.Lop_sed:
    orb $FLAG_D, %dh
    movl $2, %eax
    jmp .Lnative_loop

.Lop_clv:
    andb $~FLAG_V, %dh
    movl $2, %eax
    jmp .Lnative_loop


# ------------------------------------------------------------
# Phase 3: Register transfers
# ------------------------------------------------------------

.Lop_tax:
    movb %bl, %cl
    SET_ZN %cl
    jmp .Lop_two_cycles

.Lop_tay:
    movb %bl, %ch
    SET_ZN %ch
    jmp .Lop_two_cycles

.Lop_txa:
    movb %cl, %bl
    SET_ZN %bl
    jmp .Lop_two_cycles

.Lop_tya:
    movb %ch, %bl
    SET_ZN %bl
    jmp .Lop_two_cycles

.Lop_tsx:
    movb %bh, %cl
    SET_ZN %cl
    jmp .Lop_two_cycles

.Lop_txs:
    movb %cl, %bh
    jmp .Lop_two_cycles


# ------------------------------------------------------------
# Phase 3: Register increments and decrements
# ------------------------------------------------------------

.Lop_inx:
    incb %cl
    SET_ZN %cl
    jmp .Lop_two_cycles

.Lop_iny:
    incb %ch
    SET_ZN %ch
    jmp .Lop_two_cycles

.Lop_dex:
    decb %cl
    SET_ZN %cl
    jmp .Lop_two_cycles

.Lop_dey:
    decb %ch
    SET_ZN %ch
    jmp .Lop_two_cycles


# ------------------------------------------------------------
# Phase 5: LDA
# ------------------------------------------------------------

# ------------------------------------------------------------
# LDA
# ------------------------------------------------------------

.Lop_lda_imm:
    READ_IMMEDIATE
    movb %al, %bl
    SET_ZN %bl
    movl $2, %eax
    jmp .Lnative_loop

.Lop_lda_zp:
    ADDRESS_ZERO
    READ_MEMORY
    movb %al, %bl
    SET_ZN %bl
    movl $3, %eax
    jmp .Lnative_loop

.Lop_lda_zpx:
    ADDRESS_ZERO_X
    READ_MEMORY
    movb %al, %bl
    SET_ZN %bl
    movl $4, %eax
    jmp .Lnative_loop

.Lop_lda_abs:
    ADDRESS_ABSOLUTE
    READ_MEMORY
    movb %al, %bl
    SET_ZN %bl
    movl $4, %eax
    jmp .Lnative_loop

.Lop_lda_absx:
    ADDRESS_ABSOLUTE_X .Lop_lda_absx_cross
    READ_MEMORY
    movb %al, %bl
    SET_ZN %bl
    movl $4, %eax
    jmp .Lnative_loop

.Lop_lda_absx_cross:
    READ_MEMORY
    movb %al, %bl
    SET_ZN %bl
    movl $5, %eax
    jmp .Lnative_loop

.Lop_lda_absy:
    ADDRESS_ABSOLUTE_Y .Lop_lda_absy_cross
    READ_MEMORY
    movb %al, %bl
    SET_ZN %bl
    movl $4, %eax
    jmp .Lnative_loop

.Lop_lda_absy_cross:
    READ_MEMORY
    movb %al, %bl
    SET_ZN %bl
    movl $5, %eax
    jmp .Lnative_loop

.Lop_lda_indx:
    ADDRESS_INDIRECT_X
    READ_MEMORY
    movb %al, %bl
    SET_ZN %bl
    movl $6, %eax
    jmp .Lnative_loop

.Lop_lda_indy:
    ADDRESS_INDIRECT_Y .Lop_lda_indy_cross
    READ_MEMORY
    movb %al, %bl
    SET_ZN %bl
    movl $5, %eax
    jmp .Lnative_loop

.Lop_lda_indy_cross:
    READ_MEMORY
    movb %al, %bl
    SET_ZN %bl
    movl $6, %eax
    jmp .Lnative_loop


# ------------------------------------------------------------
# LDX
# ------------------------------------------------------------

.Lop_ldx_imm:
    READ_IMMEDIATE
    movb %al, %cl
    SET_ZN %cl
    movl $2, %eax
    jmp .Lnative_loop

.Lop_ldx_zp:
    ADDRESS_ZERO
    READ_MEMORY
    movb %al, %cl
    SET_ZN %cl
    movl $3, %eax
    jmp .Lnative_loop

.Lop_ldx_zpy:
    ADDRESS_ZERO_Y
    READ_MEMORY
    movb %al, %cl
    SET_ZN %cl
    movl $4, %eax
    jmp .Lnative_loop

.Lop_ldx_abs:
    ADDRESS_ABSOLUTE
    READ_MEMORY
    movb %al, %cl
    SET_ZN %cl
    movl $4, %eax
    jmp .Lnative_loop

.Lop_ldx_absy:
    ADDRESS_ABSOLUTE_Y .Lop_ldx_absy_cross
    READ_MEMORY
    movb %al, %cl
    SET_ZN %cl
    movl $4, %eax
    jmp .Lnative_loop

.Lop_ldx_absy_cross:
    READ_MEMORY
    movb %al, %cl
    SET_ZN %cl
    movl $5, %eax
    jmp .Lnative_loop


# ------------------------------------------------------------
# LDY
# ------------------------------------------------------------

.Lop_ldy_imm:
    READ_IMMEDIATE
    movb %al, %ch
    SET_ZN %ch
    movl $2, %eax
    jmp .Lnative_loop

.Lop_ldy_zp:
    ADDRESS_ZERO
    READ_MEMORY
    movb %al, %ch
    SET_ZN %ch
    movl $3, %eax
    jmp .Lnative_loop

.Lop_ldy_zpx:
    ADDRESS_ZERO_X
    READ_MEMORY
    movb %al, %ch
    SET_ZN %ch
    movl $4, %eax
    jmp .Lnative_loop

.Lop_ldy_abs:
    ADDRESS_ABSOLUTE
    READ_MEMORY
    movb %al, %ch
    SET_ZN %ch
    movl $4, %eax
    jmp .Lnative_loop

.Lop_ldy_absx:
    ADDRESS_ABSOLUTE_X .Lop_ldy_absx_cross
    READ_MEMORY
    movb %al, %ch
    SET_ZN %ch
    movl $4, %eax
    jmp .Lnative_loop

.Lop_ldy_absx_cross:
    READ_MEMORY
    movb %al, %ch
    SET_ZN %ch
    movl $5, %eax
    jmp .Lnative_loop


# ------------------------------------------------------------
# Phase 5: STA
# ------------------------------------------------------------

.Lop_sta_zp:
    ADDRESS_ZERO
    WRITE_MEMORY %bl
    movl $3, %eax
    jmp .Lnative_loop

.Lop_sta_zpx:
    ADDRESS_ZERO_X
    WRITE_MEMORY %bl
    movl $4, %eax
    jmp .Lnative_loop

.Lop_sta_abs:
    ADDRESS_ABSOLUTE
    WRITE_MEMORY %bl
    movl $4, %eax
    jmp .Lnative_loop

.Lop_sta_absx:
    ADDRESS_ABSOLUTE_X .Lop_sta_absx_cross
    WRITE_MEMORY %bl
    movl $5, %eax
    jmp .Lnative_loop

.Lop_sta_absx_cross:
    WRITE_MEMORY %bl
    movl $5, %eax
    jmp .Lnative_loop

.Lop_sta_absy:
    ADDRESS_ABSOLUTE_Y .Lop_sta_absy_cross
    WRITE_MEMORY %bl
    movl $5, %eax
    jmp .Lnative_loop

.Lop_sta_absy_cross:
    WRITE_MEMORY %bl
    movl $5, %eax
    jmp .Lnative_loop

.Lop_sta_indx:
    ADDRESS_INDIRECT_X
    WRITE_MEMORY %bl
    movl $6, %eax
    jmp .Lnative_loop

.Lop_sta_indy:
    ADDRESS_INDIRECT_Y .Lop_sta_indy_cross
    WRITE_MEMORY %bl
    movl $6, %eax
    jmp .Lnative_loop

.Lop_sta_indy_cross:
    WRITE_MEMORY %bl
    movl $6, %eax
    jmp .Lnative_loop


# ------------------------------------------------------------
# Phase 5: STX
# ------------------------------------------------------------

.Lop_stx_zp:
    ADDRESS_ZERO
    WRITE_MEMORY %cl
    movl $3, %eax
    jmp .Lnative_loop

.Lop_stx_zpy:
    ADDRESS_ZERO_Y
    WRITE_MEMORY %cl
    movl $4, %eax
    jmp .Lnative_loop

.Lop_stx_abs:
    ADDRESS_ABSOLUTE
    WRITE_MEMORY %cl
    movl $4, %eax
    jmp .Lnative_loop


# ------------------------------------------------------------
# Phase 5: STY
# ------------------------------------------------------------

.Lop_sty_zp:
    ADDRESS_ZERO
    WRITE_MEMORY %ch
    movl $3, %eax
    jmp .Lnative_loop

.Lop_sty_zpx:
    ADDRESS_ZERO_X
    WRITE_MEMORY %ch
    movl $4, %eax
    jmp .Lnative_loop

.Lop_sty_abs:
    ADDRESS_ABSOLUTE
    WRITE_MEMORY %ch
    movl $4, %eax
    jmp .Lnative_loop

# ------------------------------------------------------------
# Phase 10: JMP
# ------------------------------------------------------------

.Lop_jmp_abs:
    ADDRESS_ABSOLUTE
    movw %ax, %si
    movl $3, %eax
    jmp .Lnative_loop

.Lop_jmp_ind:
    ADDRESS_INDIRECT
    movw %ax, %si
    movl $5, %eax
    jmp .Lnative_loop

# ------------------------------------------------------------
# Phase 10: Stack instructions
# ------------------------------------------------------------

.Lop_pha:
    STACK_PUSH %bl
    movl $3, %eax
    jmp .Lnative_loop

.Lop_php:
    movb %dh, %dl
    orb $(FLAG_B | FLAG_U), %dl
    STACK_PUSH %dl
    movl $3, %eax
    jmp .Lnative_loop

.Lop_pla:
    STACK_POP
    movb %al, %bl
    SET_ZN %bl
    movl $4, %eax
    jmp .Lnative_loop

.Lop_plp:
    STACK_POP
    movb %al, %dh
    andb $~FLAG_B, %dh
    orb $FLAG_U, %dh
    movl $4, %eax
    jmp .Lnative_loop

# ------------------------------------------------------------
# Phase 10: JSR
# ------------------------------------------------------------

.Lop_jsr:
    FETCH_WORD

    # Preserve the destination while calculating the return address.
    pushl %eax

    # The pushed return address is PC-1 (the high operand byte).
    decw %si

    # Push return address high byte.
    movzwl %si, %eax
    shrl $8, %eax
    movb %al, %dl
    STACK_PUSH %dl

    # Push return address low byte.
    movzwl %si, %eax
    movb %al, %dl
    STACK_PUSH %dl

    # Restore destination.
    popl %eax
    movw %ax, %si

    movl $6, %eax
    jmp .Lnative_loop

# ------------------------------------------------------------
# Phase 10: RTS and RTI
# ------------------------------------------------------------

.Lop_rts:
    # Pull return address low byte.
    STACK_POP
    movzbl %al, %esi

    # Pull return address high byte.
    STACK_POP
    movzbl %al, %eax
    shll $8, %eax
    orl %esi, %eax

    # RTS resumes at the byte following the pushed address.
    incw %ax
    movw %ax, %si

    movl $6, %eax
    jmp .Lnative_loop

.Lop_rti:
    # Restore processor status.
    STACK_POP
    movb %al, %dh
    andb $~FLAG_B, %dh
    orb $FLAG_U, %dh

    # Pull PC low byte.
    STACK_POP
    movzbl %al, %esi

    # Pull PC high byte.
    STACK_POP
    movzbl %al, %eax
    shll $8, %eax
    orl %esi, %eax
    movw %ax, %si

    movl $6, %eax
    jmp .Lnative_loop

# ------------------------------------------------------------
# Phase 10: BRK
# ------------------------------------------------------------

.Lop_brk:
    # BRK consumes its padding byte.
    incw %si

    # Push return PC high byte.
    movzwl %si, %eax
    shrl $8, %eax
    movb %al, %dl
    STACK_PUSH %dl

    # Push return PC low byte.
    movzwl %si, %eax
    movb %al, %dl
    STACK_PUSH %dl

    # Push status with B and U set.
    movb %dh, %dl
    orb $(FLAG_B | FLAG_U), %dl
    STACK_PUSH %dl

    # Set interrupt disable.
    orb $FLAG_I, %dh

    # Load IRQ/BRK vector at $FFFE-$FFFF.
    movzbl 0xFFFE(%ebp), %eax
    movb 0xFFFF(%ebp), %ah
    movw %ax, %si

    movl $7, %eax
    jmp .Lnative_loop

# ------------------------------------------------------------
# Phase 6: Logical operations
# ------------------------------------------------------------

.macro LOGIC_HANDLER name, addressMacro, cycles, operation
\name:
    \addressMacro
    READ_MEMORY
    \operation %al, %bl
    SET_ZN %bl
    movl $\cycles, %eax
    jmp .Lnative_loop
.endm

.macro LOGIC_IMMEDIATE_HANDLER name, operation
\name:
    READ_IMMEDIATE
    \operation %al, %bl
    SET_ZN %bl
    movl $2, %eax
    jmp .Lnative_loop
.endm

.macro LOGIC_INDEXED_HANDLER name, addressMacro, cycles, crossCycles, operation
\name:
    \addressMacro \name\()_cross
    READ_MEMORY
    \operation %al, %bl
    SET_ZN %bl
    movl $\cycles, %eax
    jmp .Lnative_loop

\name\()_cross:
    READ_MEMORY
    \operation %al, %bl
    SET_ZN %bl
    movl $\crossCycles, %eax
    jmp .Lnative_loop
.endm

# AND

LOGIC_IMMEDIATE_HANDLER .Lop_and_imm, andb
LOGIC_HANDLER .Lop_and_zp, ADDRESS_ZERO, 3, andb
LOGIC_HANDLER .Lop_and_zpx, ADDRESS_ZERO_X, 4, andb
LOGIC_HANDLER .Lop_and_abs, ADDRESS_ABSOLUTE, 4, andb
LOGIC_INDEXED_HANDLER .Lop_and_absx, ADDRESS_ABSOLUTE_X, 4, 5, andb
LOGIC_INDEXED_HANDLER .Lop_and_absy, ADDRESS_ABSOLUTE_Y, 4, 5, andb
LOGIC_HANDLER .Lop_and_indx, ADDRESS_INDIRECT_X, 6, andb
LOGIC_INDEXED_HANDLER .Lop_and_indy, ADDRESS_INDIRECT_Y, 5, 6, andb

# ORA

LOGIC_IMMEDIATE_HANDLER .Lop_ora_imm, orb
LOGIC_HANDLER .Lop_ora_zp, ADDRESS_ZERO, 3, orb
LOGIC_HANDLER .Lop_ora_zpx, ADDRESS_ZERO_X, 4, orb
LOGIC_HANDLER .Lop_ora_abs, ADDRESS_ABSOLUTE, 4, orb
LOGIC_INDEXED_HANDLER .Lop_ora_absx, ADDRESS_ABSOLUTE_X, 4, 5, orb
LOGIC_INDEXED_HANDLER .Lop_ora_absy, ADDRESS_ABSOLUTE_Y, 4, 5, orb
LOGIC_HANDLER .Lop_ora_indx, ADDRESS_INDIRECT_X, 6, orb
LOGIC_INDEXED_HANDLER .Lop_ora_indy, ADDRESS_INDIRECT_Y, 5, 6, orb

# EOR

LOGIC_IMMEDIATE_HANDLER .Lop_eor_imm, xorb
LOGIC_HANDLER .Lop_eor_zp, ADDRESS_ZERO, 3, xorb
LOGIC_HANDLER .Lop_eor_zpx, ADDRESS_ZERO_X, 4, xorb
LOGIC_HANDLER .Lop_eor_abs, ADDRESS_ABSOLUTE, 4, xorb
LOGIC_INDEXED_HANDLER .Lop_eor_absx, ADDRESS_ABSOLUTE_X, 4, 5, xorb
LOGIC_INDEXED_HANDLER .Lop_eor_absy, ADDRESS_ABSOLUTE_Y, 4, 5, xorb
LOGIC_HANDLER .Lop_eor_indx, ADDRESS_INDIRECT_X, 6, xorb
LOGIC_INDEXED_HANDLER .Lop_eor_indy, ADDRESS_INDIRECT_Y, 5, 6, xorb


# ------------------------------------------------------------
# Phase 6: BIT
# ------------------------------------------------------------

.Lop_bit_zp:
    ADDRESS_ZERO
    READ_MEMORY
    jmp .Lbit_apply_zp

.Lop_bit_abs:
    ADDRESS_ABSOLUTE
    READ_MEMORY
    jmp .Lbit_apply_abs

.Lbit_apply_zp:
    testb %al, %bl
    setz %ah
    andb $~(FLAG_Z | FLAG_V | FLAG_N), %dh
    andb $(FLAG_N | FLAG_V), %al
    orb %al, %dh
    testb %ah, %ah
    jz .Lbit_zp_done
    orb $FLAG_Z, %dh
.Lbit_zp_done:
    movl $3, %eax
    jmp .Lnative_loop

.Lbit_apply_abs:
    testb %al, %bl
    setz %ah
    andb $~(FLAG_Z | FLAG_V | FLAG_N), %dh
    andb $(FLAG_N | FLAG_V), %al
    orb %al, %dh
    testb %ah, %ah
    jz .Lbit_abs_done
    orb $FLAG_Z, %dh
.Lbit_abs_done:
    movl $4, %eax
    jmp .Lnative_loop

# ------------------------------------------------------------
# Phase 6: Comparisons
# ------------------------------------------------------------

.macro COMPARE_HANDLER name, addressMacro, cycles, source
\name:
    \addressMacro
    READ_MEMORY
    cmpb %al, \source
    lahf

    andb $~(FLAG_C | FLAG_Z | FLAG_N), %dh

    # Carry: register >= operand (no borrow).
    movb %ah, %al
    andb $1, %al
    xorb $1, %al
    orb %al, %dh

    # Zero: subtraction result was zero.
    movb %ah, %al
    shrb $5, %al
    andb $FLAG_Z, %al
    orb %al, %dh

    # Negative: bit 7 of subtraction result.
    movb %ah, %al
    andb $0x80, %al
    orb %al, %dh

    movl $\cycles, %eax
    jmp .Lnative_loop
.endm

.macro COMPARE_IMMEDIATE_HANDLER name, source
\name:
    READ_IMMEDIATE
    cmpb %al, \source
    lahf

    andb $~(FLAG_C | FLAG_Z | FLAG_N), %dh

    movb %ah, %al
    andb $1, %al
    xorb $1, %al
    orb %al, %dh

    movb %ah, %al
    shrb $5, %al
    andb $FLAG_Z, %al
    orb %al, %dh

    movb %ah, %al
    andb $0x80, %al
    orb %al, %dh

    movl $2, %eax
    jmp .Lnative_loop
.endm

.macro COMPARE_INDEXED_HANDLER name, addressMacro, cycles, crossCycles, source
\name:
    \addressMacro \name\()_cross
    READ_MEMORY
    cmpb %al, \source
    lahf

    andb $~(FLAG_C | FLAG_Z | FLAG_N), %dh

    movb %ah, %al
    andb $1, %al
    xorb $1, %al
    orb %al, %dh

    movb %ah, %al
    shrb $5, %al
    andb $FLAG_Z, %al
    orb %al, %dh

    movb %ah, %al
    andb $0x80, %al
    orb %al, %dh

    movl $\cycles, %eax
    jmp .Lnative_loop

\name\()_cross:
    READ_MEMORY
    cmpb %al, \source
    lahf

    andb $~(FLAG_C | FLAG_Z | FLAG_N), %dh

    movb %ah, %al
    andb $1, %al
    xorb $1, %al
    orb %al, %dh

    movb %ah, %al
    shrb $5, %al
    andb $FLAG_Z, %al
    orb %al, %dh

    movb %ah, %al
    andb $0x80, %al
    orb %al, %dh

    movl $\crossCycles, %eax
    jmp .Lnative_loop
.endm

# CMP: compare accumulator.

COMPARE_IMMEDIATE_HANDLER .Lop_cmp_imm, %bl
COMPARE_HANDLER .Lop_cmp_zp, ADDRESS_ZERO, 3, %bl
COMPARE_HANDLER .Lop_cmp_zpx, ADDRESS_ZERO_X, 4, %bl
COMPARE_HANDLER .Lop_cmp_abs, ADDRESS_ABSOLUTE, 4, %bl
COMPARE_INDEXED_HANDLER .Lop_cmp_absx, ADDRESS_ABSOLUTE_X, 4, 5, %bl
COMPARE_INDEXED_HANDLER .Lop_cmp_absy, ADDRESS_ABSOLUTE_Y, 4, 5, %bl
COMPARE_HANDLER .Lop_cmp_indx, ADDRESS_INDIRECT_X, 6, %bl
COMPARE_INDEXED_HANDLER .Lop_cmp_indy, ADDRESS_INDIRECT_Y, 5, 6, %bl

# CPX: compare X.

COMPARE_IMMEDIATE_HANDLER .Lop_cpx_imm, %cl
COMPARE_HANDLER .Lop_cpx_zp, ADDRESS_ZERO, 3, %cl
COMPARE_HANDLER .Lop_cpx_abs, ADDRESS_ABSOLUTE, 4, %cl

# CPY: compare Y.

COMPARE_IMMEDIATE_HANDLER .Lop_cpy_imm, %ch
COMPARE_HANDLER .Lop_cpy_zp, ADDRESS_ZERO, 3, %ch
COMPARE_HANDLER .Lop_cpy_abs, ADDRESS_ABSOLUTE, 4, %ch

# ------------------------------------------------------------
# Shared helpers
# ------------------------------------------------------------

# ------------------------------------------------------------
# Phase 7: ADC and SBC
# ------------------------------------------------------------

.macro ADC_APPLY
    bt $8, %edx
    adcb %al, %bl

    setc %ah
    seto %al
    shlb $6, %al

    andb $~(FLAG_C | FLAG_Z | FLAG_V | FLAG_N), %dh
    orb %ah, %dh
    orb %al, %dh

    SET_ZN %bl
.endm

.macro SBC_APPLY
    bt $8, %edx
    cmc
    sbbb %al, %bl

    setnc %ah
    seto %al
    shlb $6, %al

    andb $~(FLAG_C | FLAG_Z | FLAG_V | FLAG_N), %dh
    orb %ah, %dh
    orb %al, %dh

    SET_ZN %bl
.endm

.macro ARITH_HANDLER name, addressMacro, cycles, operation
\name:
    \addressMacro
    READ_MEMORY
    \operation
    movl $\cycles, %eax
    jmp .Lnative_loop
.endm

.macro ARITH_IMMEDIATE_HANDLER name, operation
\name:
    READ_IMMEDIATE
    \operation
    movl $2, %eax
    jmp .Lnative_loop
.endm

.macro ARITH_INDEXED_HANDLER name, addressMacro, cycles, crossCycles, operation
\name:
    \addressMacro \name\()_cross
    READ_MEMORY
    \operation
    movl $\cycles, %eax
    jmp .Lnative_loop

\name\()_cross:
    READ_MEMORY
    \operation
    movl $\crossCycles, %eax
    jmp .Lnative_loop
.endm

# ADC: Add memory operand and carry to accumulator.

ARITH_IMMEDIATE_HANDLER .Lop_adc_imm, ADC_APPLY
ARITH_HANDLER .Lop_adc_zp, ADDRESS_ZERO, 3, ADC_APPLY
ARITH_HANDLER .Lop_adc_zpx, ADDRESS_ZERO_X, 4, ADC_APPLY
ARITH_HANDLER .Lop_adc_abs, ADDRESS_ABSOLUTE, 4, ADC_APPLY
ARITH_INDEXED_HANDLER .Lop_adc_absx, ADDRESS_ABSOLUTE_X, 4, 5, ADC_APPLY
ARITH_INDEXED_HANDLER .Lop_adc_absy, ADDRESS_ABSOLUTE_Y, 4, 5, ADC_APPLY
ARITH_HANDLER .Lop_adc_indx, ADDRESS_INDIRECT_X, 6, ADC_APPLY
ARITH_INDEXED_HANDLER .Lop_adc_indy, ADDRESS_INDIRECT_Y, 5, 6, ADC_APPLY

# SBC: Subtract memory operand and borrow from accumulator.

ARITH_IMMEDIATE_HANDLER .Lop_sbc_imm, SBC_APPLY
ARITH_HANDLER .Lop_sbc_zp, ADDRESS_ZERO, 3, SBC_APPLY
ARITH_HANDLER .Lop_sbc_zpx, ADDRESS_ZERO_X, 4, SBC_APPLY
ARITH_HANDLER .Lop_sbc_abs, ADDRESS_ABSOLUTE, 4, SBC_APPLY
ARITH_INDEXED_HANDLER .Lop_sbc_absx, ADDRESS_ABSOLUTE_X, 4, 5, SBC_APPLY
ARITH_INDEXED_HANDLER .Lop_sbc_absy, ADDRESS_ABSOLUTE_Y, 4, 5, SBC_APPLY
ARITH_HANDLER .Lop_sbc_indx, ADDRESS_INDIRECT_X, 6, SBC_APPLY
ARITH_INDEXED_HANDLER .Lop_sbc_indy, ADDRESS_INDIRECT_Y, 5, 6, SBC_APPLY

# ------------------------------------------------------------
# Phase 8: ASL, LSR, ROL, ROR
# ------------------------------------------------------------

.macro ASL_AL
    shlb $1, %al
.endm

.macro LSR_AL
    shrb $1, %al
.endm

.macro ROL_AL
    bt $8, %edx
    rclb $1, %al
.endm

.macro ROR_AL
    bt $8, %edx
    rcrb $1, %al
.endm

.macro ASL_BL
    shlb $1, %bl
.endm

.macro LSR_BL
    shrb $1, %bl
.endm

.macro ROL_BL
    bt $8, %edx
    rclb $1, %bl
.endm

.macro ROR_BL
    bt $8, %edx
    rcrb $1, %bl
.endm

.macro SHIFT_ACC_HANDLER name, operation
\name:
    \operation
    setc %ah
    SET_ZN %bl
    andb $~FLAG_C, %dh
    orb %ah, %dh
    movl $2, %eax
    jmp .Lnative_loop
.endm

.macro SHIFT_MEMORY_HANDLER name, addressMacro, cycles, operation
\name:
    \addressMacro
    pushl %ebx
    pushl %eax
    READ_MEMORY
    \operation
    setc %ah
    movb %al, %bh
    SET_ZN %bh
    andb $~FLAG_C, %dh
    orb %ah, %dh
    movl (%esp), %eax
    WRITE_MEMORY %bh
    addl $4, %esp
    popl %ebx
    movl $\cycles, %eax
    jmp .Lnative_loop
.endm

.macro SHIFT_INDEXED_HANDLER name, addressMacro, cycles, operation
\name:
    \addressMacro \name\()_apply
\name\()_apply:
    pushl %ebx
    pushl %eax
    READ_MEMORY
    \operation
    setc %ah
    movb %al, %bh
    SET_ZN %bh
    andb $~FLAG_C, %dh
    orb %ah, %dh
    movl (%esp), %eax
    WRITE_MEMORY %bh
    addl $4, %esp
    popl %ebx
    movl $\cycles, %eax
    jmp .Lnative_loop
.endm

# Accumulator.

SHIFT_ACC_HANDLER .Lop_asl_acc, ASL_BL
SHIFT_ACC_HANDLER .Lop_lsr_acc, LSR_BL
SHIFT_ACC_HANDLER .Lop_rol_acc, ROL_BL
SHIFT_ACC_HANDLER .Lop_ror_acc, ROR_BL

# ASL memory.

SHIFT_MEMORY_HANDLER .Lop_asl_zp, ADDRESS_ZERO, 5, ASL_AL
SHIFT_MEMORY_HANDLER .Lop_asl_zpx, ADDRESS_ZERO_X, 6, ASL_AL
SHIFT_MEMORY_HANDLER .Lop_asl_abs, ADDRESS_ABSOLUTE, 6, ASL_AL
SHIFT_INDEXED_HANDLER .Lop_asl_absx, ADDRESS_ABSOLUTE_X, 7, ASL_AL

# LSR memory.

SHIFT_MEMORY_HANDLER .Lop_lsr_zp, ADDRESS_ZERO, 5, LSR_AL
SHIFT_MEMORY_HANDLER .Lop_lsr_zpx, ADDRESS_ZERO_X, 6, LSR_AL
SHIFT_MEMORY_HANDLER .Lop_lsr_abs, ADDRESS_ABSOLUTE, 6, LSR_AL
SHIFT_INDEXED_HANDLER .Lop_lsr_absx, ADDRESS_ABSOLUTE_X, 7, LSR_AL

# ROL memory.

SHIFT_MEMORY_HANDLER .Lop_rol_zp, ADDRESS_ZERO, 5, ROL_AL
SHIFT_MEMORY_HANDLER .Lop_rol_zpx, ADDRESS_ZERO_X, 6, ROL_AL
SHIFT_MEMORY_HANDLER .Lop_rol_abs, ADDRESS_ABSOLUTE, 6, ROL_AL
SHIFT_INDEXED_HANDLER .Lop_rol_absx, ADDRESS_ABSOLUTE_X, 7, ROL_AL

# ROR memory.

SHIFT_MEMORY_HANDLER .Lop_ror_zp, ADDRESS_ZERO, 5, ROR_AL
SHIFT_MEMORY_HANDLER .Lop_ror_zpx, ADDRESS_ZERO_X, 6, ROR_AL
SHIFT_MEMORY_HANDLER .Lop_ror_abs, ADDRESS_ABSOLUTE, 6, ROR_AL
SHIFT_INDEXED_HANDLER .Lop_ror_absx, ADDRESS_ABSOLUTE_X, 7, ROR_AL

# ------------------------------------------------------------
# Phase 8: INC and DEC
# ------------------------------------------------------------

.macro INCDEC_MEMORY_HANDLER name, addressMacro, cycles, operation
\name:
    \addressMacro
    pushl %ebx
    pushl %eax
    READ_MEMORY
    \operation %al
    movb %al, %bh
    SET_ZN %bh
    movl (%esp), %eax
    WRITE_MEMORY %bh
    addl $4, %esp
    popl %ebx
    movl $\cycles, %eax
    jmp .Lnative_loop
.endm

.macro INCDEC_INDEXED_HANDLER name, addressMacro, cycles, operation
\name:
    \addressMacro \name\()_apply
\name\()_apply:
    pushl %ebx
    pushl %eax
    READ_MEMORY
    \operation %al
    movb %al, %bh
    SET_ZN %bh
    movl (%esp), %eax
    WRITE_MEMORY %bh
    addl $4, %esp
    popl %ebx
    movl $\cycles, %eax
    jmp .Lnative_loop
.endm

# INC.

INCDEC_MEMORY_HANDLER .Lop_inc_zp, ADDRESS_ZERO, 5, incb
INCDEC_MEMORY_HANDLER .Lop_inc_zpx, ADDRESS_ZERO_X, 6, incb
INCDEC_MEMORY_HANDLER .Lop_inc_abs, ADDRESS_ABSOLUTE, 6, incb
INCDEC_INDEXED_HANDLER .Lop_inc_absx, ADDRESS_ABSOLUTE_X, 7, incb

# DEC.

INCDEC_MEMORY_HANDLER .Lop_dec_zp, ADDRESS_ZERO, 5, decb
INCDEC_MEMORY_HANDLER .Lop_dec_zpx, ADDRESS_ZERO_X, 6, decb
INCDEC_MEMORY_HANDLER .Lop_dec_abs, ADDRESS_ABSOLUTE, 6, decb
INCDEC_INDEXED_HANDLER .Lop_dec_absx, ADDRESS_ABSOLUTE_X, 7, decb

.Lop_two_cycles:
    movl $2, %eax
    jmp .Lnative_loop


# ------------------------------------------------------------
# Phase 9: Conditional branches
# ------------------------------------------------------------

.macro BRANCH_HANDLER name, mask, branchOnSet
\name:
    ADDRESS_RELATIVE

    testb $\mask, %dh
    \branchOnSet .Lbranch_taken\@

    # Branch not taken: 2 cycles.
    movl $2, %eax
    jmp .Lnative_loop

.Lbranch_taken\@:
    # Save the PC immediately after the branch operand.
    pushl %esi

    # Add the signed relative offset, wrapping at 16 bits.
    addw %ax, %si

    # Compare the original and destination pages.
    movl (%esp), %eax
    xorl %esi, %eax
    testl $0xFF00, %eax
    jnz .Lbranch_cross\@

    # Branch taken, same page: 3 cycles.
    addl $4, %esp
    movl $3, %eax
    jmp .Lnative_loop

.Lbranch_cross\@:
    # Branch taken, different page: 4 cycles.
    addl $4, %esp
    movl $4, %eax
    jmp .Lnative_loop
.endm

# BPL: Branch if negative flag clear.
BRANCH_HANDLER .Lop_bpl, FLAG_N, jz

# BMI: Branch if negative flag set.
BRANCH_HANDLER .Lop_bmi, FLAG_N, jnz

# BVC: Branch if overflow flag clear.
BRANCH_HANDLER .Lop_bvc, FLAG_V, jz

# BVS: Branch if overflow flag set.
BRANCH_HANDLER .Lop_bvs, FLAG_V, jnz

# BCC: Branch if carry flag clear.
BRANCH_HANDLER .Lop_bcc, FLAG_C, jz

# BCS: Branch if carry flag set.
BRANCH_HANDLER .Lop_bcs, FLAG_C, jnz

# BNE: Branch if zero flag clear.
BRANCH_HANDLER .Lop_bne, FLAG_Z, jz

# BEQ: Branch if zero flag set.
BRANCH_HANDLER .Lop_beq, FLAG_Z, jnz

# ------------------------------------------------------------
# Cycle accounting
# ------------------------------------------------------------

.Lnative_budget_exit:
    # JLE reached this block for either zero or negative budget.
    # Negative means the last instruction exceeded the budget.
    js .Lnative_partial
    jmp .Lnative_finish

.Lnative_partial:
    negl (%esp)
    movl (%esp), %eax
    movb %al, 13(%edi)
    jmp .Lnative_finish

# ------------------------------------------------------------
# Exit and save state
# ------------------------------------------------------------

.Lnative_finish:
    movb %bl, 8(%edi)
    movb %bh, 11(%edi)
    movb %cl, 9(%edi)
    movb %ch, 10(%edi)
    movb %dh, 12(%edi)

    movw %si, 4(%edi)

    # Release the cycle-counter local.
    addl $4, %esp

    popl %ebx
    popl %esi
    popl %edi
    popl %ebp
    ret

.size Cpu6502NativeExecute, .-Cpu6502NativeExecute

# ------------------------------------------------------------
# Opcode dispatch table
# ------------------------------------------------------------

.section .rodata
.align 4

.Lopcode_table:
.set opcode, 0

.rept 256
    .if opcode == 0x80 || opcode == 0x82 || opcode == 0x89 || opcode == 0xC2 || opcode == 0xE2
        .long .Lop_nop_imm
    .elseif opcode == 0x04 || opcode == 0x44 || opcode == 0x64
        .long .Lop_nop_zp
    .elseif opcode == 0x14 || opcode == 0x34 || opcode == 0x54 || opcode == 0x74 || opcode == 0xD4 || opcode == 0xF4
        .long .Lop_nop_zpx
    .elseif opcode == 0x0C
        .long .Lop_nop_abs
    .elseif opcode == 0x1C || opcode == 0x3C || opcode == 0x5C || opcode == 0x7C || opcode == 0xDC || opcode == 0xFC
        .long .Lop_nop_absx

    # LDA
    .elseif opcode == 0xA9
        .long .Lop_lda_imm
    .elseif opcode == 0xA5
        .long .Lop_lda_zp
    .elseif opcode == 0xB5
        .long .Lop_lda_zpx
    .elseif opcode == 0xAD
        .long .Lop_lda_abs
    .elseif opcode == 0xBD
        .long .Lop_lda_absx
    .elseif opcode == 0xB9
        .long .Lop_lda_absy
    .elseif opcode == 0xA1
        .long .Lop_lda_indx
    .elseif opcode == 0xB1
        .long .Lop_lda_indy

    # LDX
    .elseif opcode == 0xA2
        .long .Lop_ldx_imm
    .elseif opcode == 0xA6
        .long .Lop_ldx_zp
    .elseif opcode == 0xB6
        .long .Lop_ldx_zpy
    .elseif opcode == 0xAE
        .long .Lop_ldx_abs
    .elseif opcode == 0xBE
        .long .Lop_ldx_absy

    # LDY
    .elseif opcode == 0xA0
        .long .Lop_ldy_imm
    .elseif opcode == 0xA4
        .long .Lop_ldy_zp
    .elseif opcode == 0xB4
        .long .Lop_ldy_zpx
    .elseif opcode == 0xAC
        .long .Lop_ldy_abs
    .elseif opcode == 0xBC
        .long .Lop_ldy_absx

    # STA
    .elseif opcode == 0x85
        .long .Lop_sta_zp
    .elseif opcode == 0x95
        .long .Lop_sta_zpx
    .elseif opcode == 0x8D
        .long .Lop_sta_abs
    .elseif opcode == 0x9D
        .long .Lop_sta_absx
    .elseif opcode == 0x99
        .long .Lop_sta_absy
    .elseif opcode == 0x81
        .long .Lop_sta_indx
    .elseif opcode == 0x91
        .long .Lop_sta_indy

    # STX
    .elseif opcode == 0x86
        .long .Lop_stx_zp
    .elseif opcode == 0x96
        .long .Lop_stx_zpy
    .elseif opcode == 0x8E
        .long .Lop_stx_abs

    # STY
    .elseif opcode == 0x84
        .long .Lop_sty_zp
    .elseif opcode == 0x94
        .long .Lop_sty_zpx
    .elseif opcode == 0x8C
        .long .Lop_sty_abs

    # Phase 10: JMP
    .elseif opcode == 0x4C
        .long .Lop_jmp_abs
    .elseif opcode == 0x6C
        .long .Lop_jmp_ind

    # Phase 10: JSR
    .elseif opcode == 0x20
        .long .Lop_jsr

    # Phase 10: Stack instructions
    .elseif opcode == 0x48
        .long .Lop_pha
    .elseif opcode == 0x08
        .long .Lop_php
    .elseif opcode == 0x68
        .long .Lop_pla
    .elseif opcode == 0x28
        .long .Lop_plp

    # Phase 10: Return instructions
    .elseif opcode == 0x60
        .long .Lop_rts
    .elseif opcode == 0x40
        .long .Lop_rti

    # Phase 10: BRK
    .elseif opcode == 0x00
        .long .Lop_brk

    # Phase 3 flag instructions
    .elseif opcode == 0x18
        .long .Lop_clc
    .elseif opcode == 0x38
        .long .Lop_sec
    .elseif opcode == 0x58
        .long .Lop_cli
    .elseif opcode == 0x78
        .long .Lop_sei
    .elseif opcode == 0xD8
        .long .Lop_cld
    .elseif opcode == 0xF8
        .long .Lop_sed
    .elseif opcode == 0xB8
        .long .Lop_clv

    # Phase 3 register transfers
    .elseif opcode == 0xAA
        .long .Lop_tax
    .elseif opcode == 0xA8
        .long .Lop_tay
    .elseif opcode == 0x8A
        .long .Lop_txa
    .elseif opcode == 0x98
        .long .Lop_tya
    .elseif opcode == 0xBA
        .long .Lop_tsx
    .elseif opcode == 0x9A
        .long .Lop_txs

    # Phase 3 increments and decrements
    .elseif opcode == 0xE8
        .long .Lop_inx
    .elseif opcode == 0xC8
        .long .Lop_iny
    .elseif opcode == 0xCA
        .long .Lop_dex
    .elseif opcode == 0x88
        .long .Lop_dey

    # Phase 6: AND
    .elseif opcode == 0x29
        .long .Lop_and_imm
    .elseif opcode == 0x25
        .long .Lop_and_zp
    .elseif opcode == 0x35
        .long .Lop_and_zpx
    .elseif opcode == 0x2D
        .long .Lop_and_abs
    .elseif opcode == 0x3D
        .long .Lop_and_absx
    .elseif opcode == 0x39
        .long .Lop_and_absy
    .elseif opcode == 0x21
        .long .Lop_and_indx
    .elseif opcode == 0x31
        .long .Lop_and_indy

    # Phase 6: ORA
    .elseif opcode == 0x09
        .long .Lop_ora_imm
    .elseif opcode == 0x05
        .long .Lop_ora_zp
    .elseif opcode == 0x15
        .long .Lop_ora_zpx
    .elseif opcode == 0x0D
        .long .Lop_ora_abs
    .elseif opcode == 0x1D
        .long .Lop_ora_absx
    .elseif opcode == 0x19
        .long .Lop_ora_absy
    .elseif opcode == 0x01
        .long .Lop_ora_indx
    .elseif opcode == 0x11
        .long .Lop_ora_indy

    # Phase 6: EOR
    .elseif opcode == 0x49
        .long .Lop_eor_imm
    .elseif opcode == 0x45
        .long .Lop_eor_zp
    .elseif opcode == 0x55
        .long .Lop_eor_zpx
    .elseif opcode == 0x4D
        .long .Lop_eor_abs
    .elseif opcode == 0x5D
        .long .Lop_eor_absx
    .elseif opcode == 0x59
        .long .Lop_eor_absy
    .elseif opcode == 0x41
        .long .Lop_eor_indx
    .elseif opcode == 0x51
        .long .Lop_eor_indy

    # Phase 6: BIT
    .elseif opcode == 0x24
        .long .Lop_bit_zp
    .elseif opcode == 0x2C
        .long .Lop_bit_abs

    # Phase 6: CMP
    .elseif opcode == 0xC9
        .long .Lop_cmp_imm
    .elseif opcode == 0xC5
        .long .Lop_cmp_zp
    .elseif opcode == 0xD5
        .long .Lop_cmp_zpx
    .elseif opcode == 0xCD
        .long .Lop_cmp_abs
    .elseif opcode == 0xDD
        .long .Lop_cmp_absx
    .elseif opcode == 0xD9
        .long .Lop_cmp_absy
    .elseif opcode == 0xC1
        .long .Lop_cmp_indx
    .elseif opcode == 0xD1
        .long .Lop_cmp_indy

    # Phase 6: CPX
    .elseif opcode == 0xE0
        .long .Lop_cpx_imm
    .elseif opcode == 0xE4
        .long .Lop_cpx_zp
    .elseif opcode == 0xEC
        .long .Lop_cpx_abs

    # Phase 6: CPY
    .elseif opcode == 0xC0
        .long .Lop_cpy_imm
    .elseif opcode == 0xC4
        .long .Lop_cpy_zp
    .elseif opcode == 0xCC
        .long .Lop_cpy_abs

    # Phase 7: ADC
    .elseif opcode == 0x69
        .long .Lop_adc_imm
    .elseif opcode == 0x65
        .long .Lop_adc_zp
    .elseif opcode == 0x75
        .long .Lop_adc_zpx
    .elseif opcode == 0x6D
        .long .Lop_adc_abs
    .elseif opcode == 0x7D
        .long .Lop_adc_absx
    .elseif opcode == 0x79
        .long .Lop_adc_absy
    .elseif opcode == 0x61
        .long .Lop_adc_indx
    .elseif opcode == 0x71
        .long .Lop_adc_indy

    # Phase 7: SBC
    .elseif opcode == 0xE9 || opcode == 0xEB
        .long .Lop_sbc_imm
    .elseif opcode == 0xE5
        .long .Lop_sbc_zp
    .elseif opcode == 0xF5
        .long .Lop_sbc_zpx
    .elseif opcode == 0xED
        .long .Lop_sbc_abs
    .elseif opcode == 0xFD
        .long .Lop_sbc_absx
    .elseif opcode == 0xF9
        .long .Lop_sbc_absy
    .elseif opcode == 0xE1
        .long .Lop_sbc_indx
    .elseif opcode == 0xF1
        .long .Lop_sbc_indy

    # Phase 8: ASL
    .elseif opcode == 0x0A
        .long .Lop_asl_acc
    .elseif opcode == 0x06
        .long .Lop_asl_zp
    .elseif opcode == 0x16
        .long .Lop_asl_zpx
    .elseif opcode == 0x0E
        .long .Lop_asl_abs
    .elseif opcode == 0x1E
        .long .Lop_asl_absx

    # Phase 8: LSR
    .elseif opcode == 0x4A
        .long .Lop_lsr_acc
    .elseif opcode == 0x46
        .long .Lop_lsr_zp
    .elseif opcode == 0x56
        .long .Lop_lsr_zpx
    .elseif opcode == 0x4E
        .long .Lop_lsr_abs
    .elseif opcode == 0x5E
        .long .Lop_lsr_absx

    # Phase 8: ROL
    .elseif opcode == 0x2A
        .long .Lop_rol_acc
    .elseif opcode == 0x26
        .long .Lop_rol_zp
    .elseif opcode == 0x36
        .long .Lop_rol_zpx
    .elseif opcode == 0x2E
        .long .Lop_rol_abs
    .elseif opcode == 0x3E
        .long .Lop_rol_absx

    # Phase 8: ROR
    .elseif opcode == 0x6A
        .long .Lop_ror_acc
    .elseif opcode == 0x66
        .long .Lop_ror_zp
    .elseif opcode == 0x76
        .long .Lop_ror_zpx
    .elseif opcode == 0x6E
        .long .Lop_ror_abs
    .elseif opcode == 0x7E
        .long .Lop_ror_absx

    # Phase 8: INC
    .elseif opcode == 0xE6
        .long .Lop_inc_zp
    .elseif opcode == 0xF6
        .long .Lop_inc_zpx
    .elseif opcode == 0xEE
        .long .Lop_inc_abs
    .elseif opcode == 0xFE
        .long .Lop_inc_absx

    # Phase 8: DEC
    .elseif opcode == 0xC6
        .long .Lop_dec_zp
    .elseif opcode == 0xD6
        .long .Lop_dec_zpx
    .elseif opcode == 0xCE
        .long .Lop_dec_abs
    .elseif opcode == 0xDE
        .long .Lop_dec_absx

    # --------------------------------------------------------
    # Phase 9: Conditional branches
    # --------------------------------------------------------

    # BPL
    .elseif opcode == 0x10
        .long .Lop_bpl

    # BMI
    .elseif opcode == 0x30
        .long .Lop_bmi

    # BVC
    .elseif opcode == 0x50
        .long .Lop_bvc

    # BVS
    .elseif opcode == 0x70
        .long .Lop_bvs

    # BCC
    .elseif opcode == 0x90
        .long .Lop_bcc

    # BCS
    .elseif opcode == 0xB0
        .long .Lop_bcs

    # BNE
    .elseif opcode == 0xD0
        .long .Lop_bne

    # BEQ
    .elseif opcode == 0xF0
        .long .Lop_beq

    .else
        .long .Lop_nop
    .endif

    .set opcode, opcode + 1
.endr

.section .note.GNU-stack,"",@progbits
