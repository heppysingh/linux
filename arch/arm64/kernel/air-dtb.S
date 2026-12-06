/* SPDX-License-Identifier: GPL-2.0 */
	.section .rodata, "a"
	.balign 8
	.globl air_dtb_start
air_dtb_start:
	.incbin "arch/arm64/boot/dts/mediatek/mt6835-xiaomi-air.dtb"
	.globl air_dtb_end
air_dtb_end:
