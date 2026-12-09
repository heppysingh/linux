// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2020 MediaTek Inc.
 */

#include <linux/err.h>
#include <linux/kernel.h>
#include <linux/leds-mtk.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <linux/thermal.h>
#include <linux/types.h>

#define BACKLIGHT_COOLING_UNLIMITED_STATE	0
#define BACKLIGHT_COOLING_MAX_STATE		100
#define MAX_BACKLIGHT_COOLER_NAME_LEN		20

struct backlight_cooling_device {
	char name[MAX_BACKLIGHT_COOLER_NAME_LEN];
	unsigned long target_state;
	unsigned long max_state;
	struct thermal_cooling_device *cdev;
	struct device *dev;
};

static int backlight_throttle(struct backlight_cooling_device *backlight_cdev,
			      unsigned long state)
{
	unsigned long bl_percent = BACKLIGHT_COOLING_MAX_STATE - state;
	int enable = (state == BACKLIGHT_COOLING_UNLIMITED_STATE) ? 0 : 1;

	setMaxBrightness(backlight_cdev->name, bl_percent, enable);
	backlight_cdev->target_state = state;
	dev_dbg(backlight_cdev->dev, "%s: set lv = %ld, bl percent = %ld\n",
		backlight_cdev->name, state, bl_percent);
	return 0;
}

static int backlight_cooling_get_max_state(struct thermal_cooling_device *cdev,
					   unsigned long *state)
{
	struct backlight_cooling_device *backlight_cdev = cdev->devdata;

	*state = backlight_cdev->max_state;
	return 0;
}

static int backlight_cooling_get_cur_state(struct thermal_cooling_device *cdev,
					   unsigned long *state)
{
	struct backlight_cooling_device *backlight_cdev = cdev->devdata;

	*state = backlight_cdev->target_state;
	return 0;
}

static int backlight_cooling_set_cur_state(struct thermal_cooling_device *cdev,
					   unsigned long state)
{
	struct backlight_cooling_device *backlight_cdev = cdev->devdata;

	if (state > backlight_cdev->max_state)
		return -EINVAL;

	if (backlight_cdev->target_state == state)
		return 0;

	return backlight_throttle(backlight_cdev, state);
}

static const struct of_device_id backlight_cooling_of_match[] = {
	{ .compatible = "mediatek,backlight-cooler", },
	{},
};
MODULE_DEVICE_TABLE(of, backlight_cooling_of_match);

static const struct thermal_cooling_device_ops backlight_cooling_ops = {
	.get_max_state = backlight_cooling_get_max_state,
	.get_cur_state = backlight_cooling_get_cur_state,
	.set_cur_state = backlight_cooling_set_cur_state,
};

static int backlight_cooling_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct backlight_cooling_device *bl_cdev;
	const char *bl_names = NULL;
	int ret;

	bl_cdev = devm_kzalloc(dev, sizeof(*bl_cdev), GFP_KERNEL);
	if (!bl_cdev)
		return -ENOMEM;

	ret = of_property_read_string(dev->of_node, "backlight-names", &bl_names);
	if (ret) {
		dev_notice(dev, "failed to parse backlight-names from DT!\n");
		return ret;
	}

	strscpy(bl_cdev->name, bl_names, sizeof(bl_cdev->name));
	bl_cdev->target_state = BACKLIGHT_COOLING_UNLIMITED_STATE;
	bl_cdev->max_state = BACKLIGHT_COOLING_MAX_STATE;
	bl_cdev->dev = dev;

	bl_cdev->cdev = thermal_of_cooling_device_register(dev->of_node,
							   bl_cdev->name,
							   bl_cdev,
							   &backlight_cooling_ops);
	if (IS_ERR(bl_cdev->cdev))
		return PTR_ERR(bl_cdev->cdev);

	platform_set_drvdata(pdev, bl_cdev);
	dev_info(dev, "register %s cooling device done\n", bl_cdev->name);
	return 0;
}

static void backlight_cooling_remove(struct platform_device *pdev)
{
	struct backlight_cooling_device *bl_cdev = platform_get_drvdata(pdev);

	if (bl_cdev && bl_cdev->cdev)
		thermal_cooling_device_unregister(bl_cdev->cdev);
}

static struct platform_driver backlight_cooling_driver = {
	.probe = backlight_cooling_probe,
	.remove = backlight_cooling_remove,
	.driver = {
		.name = "mtk-backlight-cooling",
		.of_match_table = backlight_cooling_of_match,
	},
};
module_platform_driver(backlight_cooling_driver);

MODULE_AUTHOR("Ming-Hao Chou <minghao.chou@mediatek.com>");
MODULE_DESCRIPTION("MediaTek backlight cooling driver");
MODULE_LICENSE("GPL");
