#
# Makefile for nfc devices
#
pn557-y := nfc.o sn1xx.o pn8xt.o
obj-$(CONFIG_NXP_NFC_PN8XT) += pn557.o
obj-$(CONFIG_NXP_NFC_SN1XX) += pn557.o
ccflags-$(CONFIG_NXP_NFC_SN1XX)  := -DNFC_PLATFORM=sn1xx
ccflags-$(CONFIG_NXP_NFC_PN8XT)  := -DNFC_PLATFORM=pn8xt
