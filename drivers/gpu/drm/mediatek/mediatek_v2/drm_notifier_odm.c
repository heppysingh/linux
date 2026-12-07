// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) 2019, The Linux Foundation. All rights reserved.
 */

#include <linux/notifier.h>

#include "drm_notifier_odm.h"

static BLOCKING_NOTIFIER_HEAD(odm_drm_notifier_list);

int drm_register_client(struct notifier_block *nb)
{
	return blocking_notifier_chain_register(&odm_drm_notifier_list, nb);
}
EXPORT_SYMBOL(drm_register_client);

int drm_unregister_client(struct notifier_block *nb)
{
	return blocking_notifier_chain_unregister(&odm_drm_notifier_list, nb);
}
EXPORT_SYMBOL(drm_unregister_client);

int drm_notifier_call_chain(unsigned long val, void *v)
{
	return blocking_notifier_call_chain(&odm_drm_notifier_list, val, v);
}
EXPORT_SYMBOL(drm_notifier_call_chain);
