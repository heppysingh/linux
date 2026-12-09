// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2020 MediaTek Inc.
 * Adapted for Linux 6.18.
 */

#include <linux/err.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/power_supply.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <linux/thermal.h>
#include <linux/types.h>

#define CHARGER_COOLING_UNLIMITED_STATE	0
#define CHARGER_STATE_NUM		16
#define MAX_CHARGER_COOLER_NAME_LEN	24

struct charger_cooling_device {
	char name[MAX_CHARGER_COOLER_NAME_LEN];
	unsigned long target_state;
	unsigned long max_state;
	struct thermal_cooling_device *cdev;
	struct device *dev;
	struct power_supply *chg_psy;
	int default_ichg_ua;
};

/* -1 means unlimited (uA). */
static const int master_charger_state_to_current_limit[CHARGER_STATE_NUM] = {
	-1, 3400000, 3200000, 3000000, 2800000, 2600000,
	2400000, 2200000, 2000000, 1800000, 1400000,
	1200000, 1000000, 800000, 700000, 385000
};

static int charger_set_charge_current(struct charger_cooling_device *chg,
				      int ua)
{
	union power_supply_propval prop;
	int ret;

	prop.intval = ua;
	ret = power_supply_set_property(chg->chg_psy,
					POWER_SUPPLY_PROP_CONSTANT_CHARGE_CURRENT_MAX,
					&prop);
	if (ret == -EINVAL || ret == -EACCES || ret == -EPERM) {
		if (ua < 0)
			prop.intval = chg->default_ichg_ua > 0 ?
				      chg->default_ichg_ua : 2000000;
		ret = power_supply_set_property(chg->chg_psy,
						POWER_SUPPLY_PROP_CONSTANT_CHARGE_CURRENT,
						&prop);
	}
	return ret;
}

static int charger_throttle(struct charger_cooling_device *chg,
			    unsigned long state)
{
	int limit_ua = master_charger_state_to_current_limit[state];
	int ret;

	ret = charger_set_charge_current(chg, limit_ua);
	if (ret)
		return ret;

	chg->target_state = state;
	power_supply_changed(chg->chg_psy);
	dev_dbg(chg->dev, "thermal %s: set lv = %lu (limit %d uA)\n",
		chg->name, state, limit_ua);
	return 0;
}

static int charger_cooling_get_max_state(struct thermal_cooling_device *cdev,
					 unsigned long *state)
{
	struct charger_cooling_device *chg = cdev->devdata;

	*state = chg->max_state;
	return 0;
}

static int charger_cooling_get_cur_state(struct thermal_cooling_device *cdev,
					 unsigned long *state)
{
	struct charger_cooling_device *chg = cdev->devdata;

	*state = chg->target_state;
	return 0;
}

static int charger_cooling_set_cur_state(struct thermal_cooling_device *cdev,
					 unsigned long state)
{
	struct charger_cooling_device *chg = cdev->devdata;

	if (state > chg->max_state)
		return -EINVAL;

	if (chg->target_state == state)
		return 0;

	return charger_throttle(chg, state);
}

static const struct of_device_id charger_cooling_of_match[] = {
	{ .compatible = "mediatek,mt6360-charger-cooler", },
	{ .compatible = "mediatek,mt6375-charger-cooler", },
	{ .compatible = "mediatek,charger-cooler", },
	{},
};
MODULE_DEVICE_TABLE(of, charger_cooling_of_match);

static const struct thermal_cooling_device_ops charger_cooling_ops = {
	.get_max_state = charger_cooling_get_max_state,
	.get_cur_state = charger_cooling_get_cur_state,
	.set_cur_state = charger_cooling_set_cur_state,
};

static int charger_cooling_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct device_node *np = dev->of_node;
	struct charger_cooling_device *chg;
	union power_supply_propval prop;
	const char *psy_name = NULL;

	chg = devm_kzalloc(dev, sizeof(*chg), GFP_KERNEL);
	if (!chg)
		return -ENOMEM;

	strscpy(chg->name, np->name, sizeof(chg->name));
	chg->target_state = CHARGER_COOLING_UNLIMITED_STATE;
	chg->max_state = CHARGER_STATE_NUM - 1;
	chg->dev = dev;

	if (!of_property_read_string(np, "charger-psy-name", &psy_name)) {
		chg->chg_psy = power_supply_get_by_name(psy_name);
	} else {
		chg->chg_psy = power_supply_get_by_name("mtk-master-charger");
		if (IS_ERR_OR_NULL(chg->chg_psy))
			chg->chg_psy = power_supply_get_by_name("primary_chg");
	}

	if (IS_ERR_OR_NULL(chg->chg_psy))
		return -EPROBE_DEFER;

	if (!power_supply_get_property(chg->chg_psy,
				       POWER_SUPPLY_PROP_CONSTANT_CHARGE_CURRENT,
				       &prop))
		chg->default_ichg_ua = prop.intval;
	else
		chg->default_ichg_ua = 2000000;

	chg->cdev = thermal_of_cooling_device_register(np, chg->name, chg,
						       &charger_cooling_ops);
	if (IS_ERR(chg->cdev)) {
		power_supply_put(chg->chg_psy);
		return PTR_ERR(chg->cdev);
	}

	platform_set_drvdata(pdev, chg);
	dev_info(dev, "register %s cooling device done\n", chg->name);
	return 0;
}

static void charger_cooling_remove(struct platform_device *pdev)
{
	struct charger_cooling_device *chg = platform_get_drvdata(pdev);

	if (chg) {
		if (!IS_ERR_OR_NULL(chg->cdev))
			thermal_cooling_device_unregister(chg->cdev);
		if (!IS_ERR_OR_NULL(chg->chg_psy))
			power_supply_put(chg->chg_psy);
	}
}

static struct platform_driver charger_cooling_driver = {
	.probe = charger_cooling_probe,
	.remove = charger_cooling_remove,
	.driver = {
		.name = "mtk-charger-cooling",
		.of_match_table = charger_cooling_of_match,
	},
};
module_platform_driver(charger_cooling_driver);

MODULE_AUTHOR("Henry Huang <henry.huang@mediatek.com>");
MODULE_DESCRIPTION("MediaTek charger cooling driver");
MODULE_LICENSE("GPL");
