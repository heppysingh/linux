/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Minimal MediaTek GED gralloc_extra definitions for /proc/ged.
 * Copyright (c) 2019 MediaTek Inc.
 */

#ifndef __GED_GE_H__
#define __GED_GE_H__

#include <linux/types.h>

#define GED_OK			0
#define GED_ERROR_FAIL		1
#define GED_ERROR_OOM		2
#define GED_ERROR_INVALID_PARAMS 7

#define GE_ALLOC_STRUCT_NUM	21
#define GE_MAX_REGION_SIZE	8192

#define GED_BRIDGE_COMMAND_GE_ALLOC		100
#define GED_BRIDGE_COMMAND_GE_GET		101
#define GED_BRIDGE_COMMAND_GE_SET		102
#define GED_BRIDGE_COMMAND_GE_INFO		105
#define GED_BRIDGE_COMMAND_DMABUF_SET_NAME	107

struct GED_BRIDGE_PACKAGE {
	uint32_t ui32FunctionID;
	int32_t i32Size;
	void *pvParamIn;
	int32_t i32InBufferSize;
	void *pvParamOut;
	int32_t i32OutBufferSize;
};

struct GED_BRIDGE_IN_GE_ALLOC {
	int region_num;
	uint32_t region_sizes[];
};

struct GED_BRIDGE_OUT_GE_ALLOC {
	int ge_fd;
	int eError;
};

struct GED_BRIDGE_IN_GE_GET {
	int ge_fd;
	int region_id;
	int uint32_offset;
	int uint32_size;
};

struct GED_BRIDGE_OUT_GE_GET {
	int eError;
	uint32_t data[];
};

struct GED_BRIDGE_IN_GE_SET {
	int ge_fd;
	int region_id;
	int uint32_offset;
	int uint32_size;
	uint32_t data[];
};

struct GED_BRIDGE_OUT_GE_SET {
	int eError;
};

struct GED_BRIDGE_IN_GE_INFO {
	int ge_fd;
};

struct GED_BRIDGE_OUT_GE_INFO {
	uint64_t unique_id;
	int eError;
};

int ged_ge_init(void);
void ged_ge_exit(void);
int ged_bridge_ge_alloc(struct GED_BRIDGE_IN_GE_ALLOC *in,
			struct GED_BRIDGE_OUT_GE_ALLOC *out);
int ged_bridge_ge_get(struct GED_BRIDGE_IN_GE_GET *in,
		      struct GED_BRIDGE_OUT_GE_GET *out,
		      int output_buffer_size);
int ged_bridge_ge_set(struct GED_BRIDGE_IN_GE_SET *in,
		      struct GED_BRIDGE_OUT_GE_SET *out,
		      int input_buffer_size);
int ged_bridge_ge_info(struct GED_BRIDGE_IN_GE_INFO *in,
		       struct GED_BRIDGE_OUT_GE_INFO *out);

#endif /* __GED_GE_H__ */
