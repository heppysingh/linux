# SPDX-License-Identifier: GPL-2.0
obj-$(CONFIG_MITEE_SUPPORT) += mitee.o
mitee-y :=	core.o \
		call.o \
		rpc.o \
		supp.o \
		shm_pool.o \
		device.o \
		mitee_memlog.o
mitee-$(CONFIG_OPTEE_BENCHMARK) += bench.o
