// SPDX-License-Identifier: GPL-2.0
/*
 * MediaTek GED gralloc_extra metadata FD backend.
 * Copyright (c) 2019 MediaTek Inc.
 */

#include <linux/anon_inodes.h>
#include <linux/atomic.h>
#include <linux/file.h>
#include <linux/fs.h>
#include <linux/mutex.h>
#include <linux/slab.h>
#include <linux/string.h>

#include "ged_ge.h"

struct ge_entry {
	uint64_t unique_id;
	struct mutex lock;
	int region_num;
	uint32_t *region_sizes;
	uint32_t **region_data;
};

static struct kmem_cache *ge_cache;
static atomic64_t ge_serial = ATOMIC64_INIT(0);

static int ge_entry_release(struct inode *inode, struct file *file)
{
	struct ge_entry *entry = file->private_data;
	int i;

	if (!entry)
		return 0;

	for (i = 0; i < entry->region_num; i++)
		kfree(entry->region_data[i]);
	kfree(entry->region_data);
	kfree(entry->region_sizes);
	mutex_destroy(&entry->lock);
	kmem_cache_free(ge_cache, entry);
	return 0;
}

static const struct file_operations ge_entry_fops = {
	.release = ge_entry_release,
};

int ged_ge_init(void)
{
	ge_cache = kmem_cache_create("gralloc_extra",
				     sizeof(struct ge_entry), 0, 0, NULL);
	return ge_cache ? 0 : -ENOMEM;
}

void ged_ge_exit(void)
{
	kmem_cache_destroy(ge_cache);
	ge_cache = NULL;
}

static bool valid_parameters(struct ge_entry *entry, int region_id,
			     int u32_offset, int u32_size)
{
	u32 max_words = GE_MAX_REGION_SIZE / sizeof(uint32_t);
	u64 end_bytes;

	if (region_id < 0 || region_id >= entry->region_num)
		return false;
	if (u32_offset < 0 || u32_offset >= max_words)
		return false;
	if (u32_size <= 0 || u32_size > max_words)
		return false;

	end_bytes = ((u64)u32_offset + (u64)u32_size) * sizeof(uint32_t);
	return end_bytes <= entry->region_sizes[region_id];
}

int ged_bridge_ge_alloc(struct GED_BRIDGE_IN_GE_ALLOC *in,
			struct GED_BRIDGE_OUT_GE_ALLOC *out)
{
	struct ge_entry *entry;
	struct file *file;
	int region_num = GE_ALLOC_STRUCT_NUM;
	int fd, i;

	out->ge_fd = -1;
	out->eError = GED_ERROR_OOM;

	entry = kmem_cache_zalloc(ge_cache, GFP_KERNEL);
	if (!entry)
		return 0;

	mutex_init(&entry->lock);
	entry->region_num = region_num;
	entry->region_sizes = kcalloc(region_num, sizeof(uint32_t), GFP_KERNEL);
	entry->region_data = kcalloc(region_num, sizeof(uint32_t *), GFP_KERNEL);
	if (!entry->region_sizes || !entry->region_data)
		goto err_alloc;

	for (i = 0; i < region_num; i++) {
		if (in->region_sizes[i] == 0 ||
		    in->region_sizes[i] > GE_MAX_REGION_SIZE)
			goto err_alloc;
		entry->region_sizes[i] = in->region_sizes[i];
	}

	fd = get_unused_fd_flags(O_CLOEXEC);
	if (fd < 0)
		goto err_alloc;

	file = anon_inode_getfile("gralloc_extra", &ge_entry_fops, entry, 0);
	if (IS_ERR(file)) {
		put_unused_fd(fd);
		goto err_alloc;
	}

	entry->unique_id = (uint64_t)atomic64_fetch_inc(&ge_serial);
	fd_install(fd, file);

	out->ge_fd = fd;
	out->eError = GED_OK;
	return 0;

err_alloc:
	kfree(entry->region_data);
	kfree(entry->region_sizes);
	mutex_destroy(&entry->lock);
	kmem_cache_free(ge_cache, entry);
	return 0;
}

int ged_bridge_ge_get(struct GED_BRIDGE_IN_GE_GET *in,
		      struct GED_BRIDGE_OUT_GE_GET *out,
		      int output_buffer_size)
{
	u32 max_words = GE_MAX_REGION_SIZE / sizeof(uint32_t);
	struct ge_entry *entry;
	struct file *file;
	size_t expected;

	if (in->uint32_offset < 0 || in->uint32_offset >= max_words ||
	    in->uint32_size <= 0 || in->uint32_size > max_words)
		return -EFAULT;

	expected = sizeof(*out) + (size_t)in->uint32_size * sizeof(uint32_t);
	if (output_buffer_size != expected)
		return -EFAULT;

	file = fget(in->ge_fd);
	if (!file || file->f_op != &ge_entry_fops) {
		if (file)
			fput(file);
		return -EFAULT;
	}

	entry = file->private_data;
	if (!valid_parameters(entry, in->region_id,
			      in->uint32_offset, in->uint32_size)) {
		out->eError = GED_ERROR_FAIL;
		fput(file);
		return 0;
	}

	mutex_lock(&entry->lock);
	if (entry->region_data[in->region_id]) {
		memcpy(out->data,
		       entry->region_data[in->region_id] + in->uint32_offset,
		       (size_t)in->uint32_size * sizeof(uint32_t));
	} else {
		memset(out->data, 0,
		       (size_t)in->uint32_size * sizeof(uint32_t));
	}
	mutex_unlock(&entry->lock);

	out->eError = GED_OK;
	fput(file);
	return 0;
}

int ged_bridge_ge_set(struct GED_BRIDGE_IN_GE_SET *in,
		      struct GED_BRIDGE_OUT_GE_SET *out,
		      int input_buffer_size)
{
	u32 max_words = GE_MAX_REGION_SIZE / sizeof(uint32_t);
	struct ge_entry *entry;
	struct file *file;
	size_t expected;

	if (in->uint32_offset < 0 || in->uint32_offset >= max_words ||
	    in->uint32_size <= 0 || in->uint32_size > max_words)
		return -EFAULT;

	expected = sizeof(*in) + (size_t)in->uint32_size * sizeof(uint32_t);
	if (input_buffer_size != expected)
		return -EFAULT;

	file = fget(in->ge_fd);
	if (!file || file->f_op != &ge_entry_fops) {
		if (file)
			fput(file);
		return -EFAULT;
	}

	entry = file->private_data;
	if (!valid_parameters(entry, in->region_id,
			      in->uint32_offset, in->uint32_size)) {
		out->eError = GED_ERROR_FAIL;
		fput(file);
		return 0;
	}

	mutex_lock(&entry->lock);
	if (!entry->region_data[in->region_id]) {
		entry->region_data[in->region_id] =
			kzalloc(entry->region_sizes[in->region_id], GFP_KERNEL);
		if (!entry->region_data[in->region_id]) {
			mutex_unlock(&entry->lock);
			out->eError = GED_ERROR_OOM;
			fput(file);
			return 0;
		}
	}
	memcpy(entry->region_data[in->region_id] + in->uint32_offset,
	       in->data, (size_t)in->uint32_size * sizeof(uint32_t));
	mutex_unlock(&entry->lock);

	out->eError = GED_OK;
	fput(file);
	return 0;
}

int ged_bridge_ge_info(struct GED_BRIDGE_IN_GE_INFO *in,
		       struct GED_BRIDGE_OUT_GE_INFO *out)
{
	struct ge_entry *entry;
	struct file *file;

	file = fget(in->ge_fd);
	if (!file || file->f_op != &ge_entry_fops) {
		if (file)
			fput(file);
		return -EFAULT;
	}

	entry = file->private_data;
	out->unique_id = entry->unique_id;
	out->eError = GED_OK;
	fput(file);
	return 0;
}
