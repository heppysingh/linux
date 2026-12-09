// SPDX-License-Identifier: GPL-2.0
/*
 * Minimal MediaTek GED (/proc/ged) bridge driver.
 * Copyright (c) 2019 MediaTek Inc.
 */

#include <linux/compat.h>
#include <linux/fs.h>
#include <linux/init.h>
#include <linux/ioctl.h>
#include <linux/proc_fs.h>
#include <linux/slab.h>
#include <linux/uaccess.h>

#include "ged_ge.h"

#define GED_MAX_IOCTL_BUF	(64 * 1024)
#define GED_GET_BRIDGE_ID(x)	_IOC_NR(x)

static int ged_open(struct inode *inode, struct file *filp)
{
	filp->private_data = NULL;
	return 0;
}

static int ged_release(struct inode *inode, struct file *filp)
{
	return 0;
}

static long ged_dispatch(struct GED_BRIDGE_PACKAGE *pkg)
{
	void *in = NULL, *out = NULL;
	int in_size = pkg->i32InBufferSize;
	int out_size = pkg->i32OutBufferSize;
	unsigned int cmd_id = GED_GET_BRIDGE_ID(pkg->ui32FunctionID);
	int alloc_in_size;
	long ret = -EFAULT;

	if (in_size <= 0 || out_size <= 0 ||
	    in_size > GED_MAX_IOCTL_BUF || out_size > GED_MAX_IOCTL_BUF)
		return -EINVAL;

	alloc_in_size = in_size;
	if (cmd_id == GED_BRIDGE_COMMAND_GE_ALLOC) {
		int min_sz = sizeof(int) +
			     sizeof(uint32_t) * GE_ALLOC_STRUCT_NUM;

		if (in_size < min_sz)
			return -EINVAL;
		alloc_in_size = min_sz;
	}

	in = kmalloc(alloc_in_size, GFP_KERNEL);
	out = kzalloc(out_size, GFP_KERNEL);
	if (!in || !out) {
		ret = -ENOMEM;
		goto out_free;
	}

	if (copy_from_user(in, pkg->pvParamIn, alloc_in_size))
		goto out_free;

	switch (cmd_id) {
	case GED_BRIDGE_COMMAND_GE_ALLOC:
		if (in_size < sizeof(struct GED_BRIDGE_IN_GE_ALLOC) ||
		    out_size < sizeof(struct GED_BRIDGE_OUT_GE_ALLOC))
			goto out_free;
		ret = ged_bridge_ge_alloc(in, out);
		break;
	case GED_BRIDGE_COMMAND_GE_GET:
		if (in_size < sizeof(struct GED_BRIDGE_IN_GE_GET) ||
		    out_size < sizeof(struct GED_BRIDGE_OUT_GE_GET))
			goto out_free;
		ret = ged_bridge_ge_get(in, out, out_size);
		break;
	case GED_BRIDGE_COMMAND_GE_SET:
		if (in_size < sizeof(struct GED_BRIDGE_IN_GE_SET) ||
		    out_size < sizeof(struct GED_BRIDGE_OUT_GE_SET))
			goto out_free;
		ret = ged_bridge_ge_set(in, out, in_size);
		break;
	case GED_BRIDGE_COMMAND_GE_INFO:
		if (in_size < sizeof(struct GED_BRIDGE_IN_GE_INFO) ||
		    out_size < sizeof(struct GED_BRIDGE_OUT_GE_INFO))
			goto out_free;
		ret = ged_bridge_ge_info(in, out);
		break;
	default:
		/*
		 * Return zeroed output buffer (eError == GED_OK == 0) for
		 * optional DVFS/log/notify bridge queries so userspace HALs
		 * operate without failing initialization.
		 */
		ret = 0;
		break;
	}

	if (!ret && copy_to_user(pkg->pvParamOut, out, out_size))
		ret = -EFAULT;

out_free:
	kfree(in);
	kfree(out);
	return ret;
}

static long ged_ioctl(struct file *filp, unsigned int cmd, unsigned long arg)
{
	struct GED_BRIDGE_PACKAGE pkg;

	if (copy_from_user(&pkg, (void __user *)arg, sizeof(pkg)))
		return -EFAULT;

	return ged_dispatch(&pkg);
}

#ifdef CONFIG_COMPAT
static long ged_ioctl_compat(struct file *filp, unsigned int cmd,
			     unsigned long arg)
{
	struct ged_bridge_package_32 {
		uint32_t ui32FunctionID;
		int32_t i32Size;
		compat_uptr_t ui32ParamIn;
		int32_t i32InBufferSize;
		compat_uptr_t ui32ParamOut;
		int32_t i32OutBufferSize;
	} pkg32;
	struct GED_BRIDGE_PACKAGE pkg;

	if (copy_from_user(&pkg32, (void __user *)arg, sizeof(pkg32)))
		return -EFAULT;

	pkg.ui32FunctionID = pkg32.ui32FunctionID;
	pkg.i32Size = sizeof(pkg);
	pkg.pvParamIn = compat_ptr(pkg32.ui32ParamIn);
	pkg.i32InBufferSize = pkg32.i32InBufferSize;
	pkg.pvParamOut = compat_ptr(pkg32.ui32ParamOut);
	pkg.i32OutBufferSize = pkg32.i32OutBufferSize;

	return ged_dispatch(&pkg);
}
#endif

static const struct proc_ops ged_proc_fops = {
	.proc_open = ged_open,
	.proc_release = ged_release,
	.proc_lseek = noop_llseek,
	.proc_ioctl = ged_ioctl,
#ifdef CONFIG_COMPAT
	.proc_compat_ioctl = ged_ioctl_compat,
#endif
};

static int __init ged_init(void)
{
	int ret;

	ret = ged_ge_init();
	if (ret)
		return ret;

	if (!proc_create("ged", 0666, NULL, &ged_proc_fops)) {
		ged_ge_exit();
		return -ENOMEM;
	}

	pr_info("mtk-ged: registered /proc/ged\n");
	return 0;
}
device_initcall(ged_init);
