# SPDX-License-Identifier: GPL-2.0
###############################################################################
# Bluetooth character device driver (built-in / connac1x)
###############################################################################

ifeq ("$(TARGET_BUILD_VARIANT)","user")
    ccflags-y += -D FW_LOG_DEFAULT_ON=0
else
    ccflags-y += -D FW_LOG_DEFAULT_ON=1
endif

ccflags-y += -D CONNAC1X_CHIPID=$(BT_PLATFORM)
ccflags-y += -D ENABLE_LOW_POWER_DEBUG=0
ccflags-y += -D MTK_WCN_WMT_STP_EXP_SYMBOL_ABSTRACT
ccflags-y += -D MTK_WCN_REMOVE_KERNEL_MODULE
ccflags-y += -D CREATE_NODE_DYNAMIC=1

ifeq ($(CONFIG_MTK_CONN_LTE_IDC_SUPPORT),y)
    ccflags-y += -D WMT_IDC_SUPPORT=1
else
    ccflags-y += -D WMT_IDC_SUPPORT=0
endif

ccflags-y += -I$(src)/../../../common/common_main/include
ccflags-y += -I$(src)/../../../common/common_main/linux/include
ifneq ($(CONFIG_MTK_CONNSYS_DEDICATED_LOG_PATH),)
ccflags-y += -I$(src)/../../../common/debug_utility
endif
ccflags-y += -I$(src)/../include/btif
ccflags-y += -I$(src)/../../../compat/include

MODULE_NAME := bt_drv_$(BT_PLATFORM)
obj-y += $(MODULE_NAME).o

$(MODULE_NAME)-objs += stp_chrdev_bt.o
$(MODULE_NAME)-objs += btmtk_dbg.o btmtk_dbg_tp_evt_if.o
ifneq ($(CONFIG_MTK_CONNSYS_DEDICATED_LOG_PATH),)
$(MODULE_NAME)-objs += fw_log_bt.o
endif
