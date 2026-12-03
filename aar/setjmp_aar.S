/*
 * setjmp_aar.S -- ARM EABI nonlocal jump support without libgcc unwinding.
 *
 * Newlib's ARM setjmp is unwind-aware and pulls a non-PIE libgcc unwinder.
 * Quake only needs the standard saved-register jump semantics.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
	.syntax unified
	.arm
	.text
	.align 2

	.global setjmp
	.type setjmp, %function
setjmp:
	stmia r0!, {r4-r11, sp, lr}
	vstmia r0, {d8-d15}
	mov r0, #0
	tst lr, #1
	moveq pc, lr
	bx lr
	.size setjmp, .-setjmp

	.global longjmp
	.type longjmp, %function
longjmp:
	ldmia r0!, {r4-r11, sp, lr}
	vldmia r0, {d8-d15}
	movs r0, r1
	moveq r0, #1
	tst lr, #1
	moveq pc, lr
	bx lr
	.size longjmp, .-longjmp
