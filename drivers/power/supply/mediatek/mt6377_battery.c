// SPDX-License-Identifier: GPL-2.0
/*
 * MediaTek MT6377 PMIC Battery & Fuel Gauge Driver
 *
 * Exposes standard "battery" power_supply (and automatic thermal zone via
 * POWER_SUPPLY_PROP_TEMP) using MT6377 AUXADC channels (batadc, bat-temp),
 * PMIC BATON presence detect, and companion charger power supply status.
 */

#include <linux/iio/consumer.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/power_supply.h>
#include <linux/regmap.h>
#include <linux/slab.h>
#include <linux/string.h>

#define MT6377_RG_BATON_ANA_MON0	0x0e08
#define MT6377_AD_BATON_UNDET_MASK	BIT(1)

#define DEFAULT_RBAT_PULL_UP_R		100000
#define DEFAULT_RBAT_PULL_UP_VOLT	2700
#define DEFAULT_CHARGE_FULL_UAH		5000000
#define DEFAULT_TEMP_TENTH_C		250

struct mt6377_bat_temp_entry {
	int temp_c;
	int resistance_ohm;
};

/* 100k NTC lookup table (-40 C to 85 C) from MT6835 battery profile */
static const struct mt6377_bat_temp_entry mt6377_bat_ntc_table[] = {
	{ -40, 4251000 }, { -35, 3005000 }, { -30, 2149000 }, { -25, 1554000 },
	{ -20, 1135000 }, { -15,  837800 }, { -10,  624100 }, {  -5,  469100 },
	{   0,  355600 }, {   5,  271800 }, {  10,  209400 }, {  15,  162500 },
	{  20,  127000 }, {  25,  100000 }, {  30,   79230 }, {  35,   63180 },
	{  40,   50680 }, {  45,   40900 }, {  50,   33190 }, {  55,   27090 },
	{  60,   22220 }, {  65,   18322 }, {  70,   15184 }, {  75,   12635 },
	{  80,   10565 }, {  85,    8872 },
};

struct mt6377_ocv_soc_entry {
	int mv;
	int soc;
};

/* 5000mAh Li-Po OCV -> SOC (%) curve from MT6835 battery0_profile_t0 */
static const struct mt6377_ocv_soc_entry mt6377_ocv_table[] = {
	{ 4414, 100 }, { 4345,  96 }, { 4278,  91 }, { 4218,  86 },
	{ 4161,  80 }, { 4104,  75 }, { 4049,  70 }, { 3999,  65 },
	{ 3943,  60 }, { 3883,  54 }, { 3848,  49 }, { 3812,  42 },
	{ 3782,  33 }, { 3752,  27 }, { 3725,  20 }, { 3686,  12 },
	{ 3651,   6 }, { 3562,   3 }, { 3408,   0 },
};

struct mt6377_battery {
	struct device *dev;
	struct regmap *regmap;
	struct iio_channel *chan_bat_temp;
	struct iio_channel *chan_bat_volt;
	struct power_supply *psy;
	struct power_supply *chg_psy;
	const char *chg_psy_name;
	u32 pullup_r;
	u32 pullup_volt_mv;
	int last_temp_tenth_c;
	int last_volt_uv;
};

static int mt6377_bat_res_to_temp_tenth_c(int r_ohm)
{
	int i;
	int n = ARRAY_SIZE(mt6377_bat_ntc_table);

	if (r_ohm >= mt6377_bat_ntc_table[0].resistance_ohm)
		return mt6377_bat_ntc_table[0].temp_c * 10;

	if (r_ohm <= mt6377_bat_ntc_table[n - 1].resistance_ohm)
		return mt6377_bat_ntc_table[n - 1].temp_c * 10;

	for (i = 0; i < n - 1; i++) {
		const struct mt6377_bat_temp_entry *hi = &mt6377_bat_ntc_table[i];
		const struct mt6377_bat_temp_entry *lo = &mt6377_bat_ntc_table[i + 1];

		if (r_ohm <= hi->resistance_ohm && r_ohm >= lo->resistance_ohm) {
			int t_hi = hi->temp_c * 10;
			int t_lo = lo->temp_c * 10;

			return t_hi + mult_frac(t_lo - t_hi,
						hi->resistance_ohm - r_ohm,
						hi->resistance_ohm - lo->resistance_ohm);
		}
	}

	return DEFAULT_TEMP_TENTH_C;
}

static int mt6377_bat_read_temp_tenth_c(struct mt6377_battery *bat)
{
	int mv = 0, ret;
	s64 delta_v, r_ntc;

	if (IS_ERR_OR_NULL(bat->chan_bat_temp))
		return bat->last_temp_tenth_c;

	ret = iio_read_channel_processed(bat->chan_bat_temp, &mv);
	if (ret < 0)
		return bat->last_temp_tenth_c;

	if (mv <= 0)
		return bat->last_temp_tenth_c;

	delta_v = (s64)bat->pullup_volt_mv - mv;
	if (delta_v <= 10)
		delta_v = 10;

	r_ntc = div_s64((s64)bat->pullup_r * mv, delta_v);
	bat->last_temp_tenth_c = mt6377_bat_res_to_temp_tenth_c((int)r_ntc);
	return bat->last_temp_tenth_c;
}

static int mt6377_bat_read_volt_uv(struct mt6377_battery *bat)
{
	int mv = 0, ret;

	if (IS_ERR_OR_NULL(bat->chan_bat_volt))
		return bat->last_volt_uv;

	ret = iio_read_channel_processed(bat->chan_bat_volt, &mv);
	if (ret < 0 || mv <= 0)
		return bat->last_volt_uv;

	bat->last_volt_uv = mv * 1000;
	return bat->last_volt_uv;
}

static int mt6377_bat_volt_to_soc(int volt_uv)
{
	int mv = volt_uv / 1000;
	int i, n = ARRAY_SIZE(mt6377_ocv_table);

	if (mv >= mt6377_ocv_table[0].mv)
		return 100;
	if (mv <= mt6377_ocv_table[n - 1].mv)
		return 0;

	for (i = 0; i < n - 1; i++) {
		const struct mt6377_ocv_soc_entry *hi = &mt6377_ocv_table[i];
		const struct mt6377_ocv_soc_entry *lo = &mt6377_ocv_table[i + 1];

		if (mv <= hi->mv && mv >= lo->mv)
			return lo->soc + mult_frac(hi->soc - lo->soc,
						   mv - lo->mv,
						   hi->mv - lo->mv);
	}

	return 50;
}

static struct power_supply *mt6377_bat_get_chg_psy(struct mt6377_battery *bat)
{
	if (!bat->chg_psy)
		bat->chg_psy = power_supply_get_by_name(bat->chg_psy_name);
	return bat->chg_psy;
}

static int mt6377_bat_is_present(struct mt6377_battery *bat)
{
	unsigned int regval = 0;
	int ret;

	if (bat->regmap) {
		ret = regmap_read(bat->regmap, MT6377_RG_BATON_ANA_MON0, &regval);
		if (!ret)
			return !(regval & MT6377_AD_BATON_UNDET_MASK);
	}

	return mt6377_bat_read_volt_uv(bat) > 2500000;
}

static int mt6377_bat_get_property(struct power_supply *psy,
				   enum power_supply_property psp,
				   union power_supply_propval *val)
{
	struct mt6377_battery *bat = power_supply_get_drvdata(psy);
	struct power_supply *chg = mt6377_bat_get_chg_psy(bat);
	union power_supply_propval chg_val;
	int tbat;

	switch (psp) {
	case POWER_SUPPLY_PROP_STATUS:
		if (chg && power_supply_get_property(chg, POWER_SUPPLY_PROP_STATUS, &chg_val) >= 0) {
			val->intval = chg_val.intval;
		} else {
			val->intval = POWER_SUPPLY_STATUS_DISCHARGING;
		}
		break;
	case POWER_SUPPLY_PROP_HEALTH:
		tbat = mt6377_bat_read_temp_tenth_c(bat);
		if (tbat <= -100)
			val->intval = POWER_SUPPLY_HEALTH_COLD;
		else if (tbat <= 480)
			val->intval = POWER_SUPPLY_HEALTH_GOOD;
		else if (tbat < 600)
			val->intval = POWER_SUPPLY_HEALTH_WARM;
		else
			val->intval = POWER_SUPPLY_HEALTH_OVERHEAT;
		break;
	case POWER_SUPPLY_PROP_PRESENT:
		val->intval = mt6377_bat_is_present(bat);
		break;
	case POWER_SUPPLY_PROP_TECHNOLOGY:
		val->intval = POWER_SUPPLY_TECHNOLOGY_LIPO;
		break;
	case POWER_SUPPLY_PROP_VOLTAGE_NOW:
		val->intval = mt6377_bat_read_volt_uv(bat);
		break;
	case POWER_SUPPLY_PROP_TEMP:
		val->intval = mt6377_bat_read_temp_tenth_c(bat);
		break;
	case POWER_SUPPLY_PROP_CAPACITY:
		val->intval = mt6377_bat_volt_to_soc(mt6377_bat_read_volt_uv(bat));
		break;
	case POWER_SUPPLY_PROP_CHARGE_FULL:
	case POWER_SUPPLY_PROP_CHARGE_FULL_DESIGN:
		val->intval = DEFAULT_CHARGE_FULL_UAH;
		break;
	case POWER_SUPPLY_PROP_CURRENT_NOW:
		val->intval = 0;
		break;
	case POWER_SUPPLY_PROP_CYCLE_COUNT:
		val->intval = 0;
		break;
	case POWER_SUPPLY_PROP_CONSTANT_CHARGE_CURRENT:
		if (chg && power_supply_get_property(chg, psp, &chg_val) >= 0)
			val->intval = chg_val.intval;
		else
			val->intval = 0;
		break;
	default:
		return -EINVAL;
	}

	return 0;
}

static int mt6377_bat_set_property(struct power_supply *psy,
				   enum power_supply_property psp,
				   const union power_supply_propval *val)
{
	struct mt6377_battery *bat = power_supply_get_drvdata(psy);
	struct power_supply *chg = mt6377_bat_get_chg_psy(bat);

	if (psp == POWER_SUPPLY_PROP_CONSTANT_CHARGE_CURRENT && chg)
		return power_supply_set_property(chg, psp, val);

	return -EINVAL;
}

static int mt6377_bat_property_is_writeable(struct power_supply *psy,
					    enum power_supply_property psp)
{
	return psp == POWER_SUPPLY_PROP_CONSTANT_CHARGE_CURRENT;
}

static enum power_supply_property mt6377_bat_props[] = {
	POWER_SUPPLY_PROP_STATUS,
	POWER_SUPPLY_PROP_HEALTH,
	POWER_SUPPLY_PROP_PRESENT,
	POWER_SUPPLY_PROP_TECHNOLOGY,
	POWER_SUPPLY_PROP_VOLTAGE_NOW,
	POWER_SUPPLY_PROP_TEMP,
	POWER_SUPPLY_PROP_CAPACITY,
	POWER_SUPPLY_PROP_CHARGE_FULL,
	POWER_SUPPLY_PROP_CHARGE_FULL_DESIGN,
	POWER_SUPPLY_PROP_CURRENT_NOW,
	POWER_SUPPLY_PROP_CYCLE_COUNT,
	POWER_SUPPLY_PROP_CONSTANT_CHARGE_CURRENT,
};

static const struct power_supply_desc mt6377_bat_desc = {
	.name = "battery",
	.type = POWER_SUPPLY_TYPE_BATTERY,
	.properties = mt6377_bat_props,
	.num_properties = ARRAY_SIZE(mt6377_bat_props),
	.get_property = mt6377_bat_get_property,
	.set_property = mt6377_bat_set_property,
	.property_is_writeable = mt6377_bat_property_is_writeable,
};

static int mt6377_battery_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct mt6377_battery *bat;
	struct power_supply_config psy_cfg = {};
	int ret;

	bat = devm_kzalloc(dev, sizeof(*bat), GFP_KERNEL);
	if (!bat)
		return -ENOMEM;

	bat->dev = dev;
	bat->regmap = dev_get_regmap(dev->parent, NULL);
	bat->last_temp_tenth_c = DEFAULT_TEMP_TENTH_C;
	bat->last_volt_uv = 4000000;

	if (of_property_read_u32(dev->of_node, "rbat-pull-up-r", &bat->pullup_r))
		bat->pullup_r = DEFAULT_RBAT_PULL_UP_R;
	if (of_property_read_u32(dev->of_node, "rbat-pull-up-volt", &bat->pullup_volt_mv))
		bat->pullup_volt_mv = DEFAULT_RBAT_PULL_UP_VOLT;
	if (of_property_read_string(dev->of_node, "charger-psy-name", &bat->chg_psy_name))
		bat->chg_psy_name = "primary_chg";

	bat->chan_bat_temp = devm_iio_channel_get(dev, "pmic_battery_temp");
	if (IS_ERR(bat->chan_bat_temp)) {
		ret = PTR_ERR(bat->chan_bat_temp);
		if (ret == -EPROBE_DEFER)
			return ret;
		dev_warn(dev, "pmic_battery_temp channel unavailable: %d\n", ret);
		bat->chan_bat_temp = NULL;
	}

	bat->chan_bat_volt = devm_iio_channel_get(dev, "pmic_battery_voltage");
	if (IS_ERR(bat->chan_bat_volt)) {
		ret = PTR_ERR(bat->chan_bat_volt);
		if (ret == -EPROBE_DEFER)
			return ret;
		dev_warn(dev, "pmic_battery_voltage channel unavailable: %d\n", ret);
		bat->chan_bat_volt = NULL;
	}

	psy_cfg.drv_data = bat;
	psy_cfg.fwnode = dev_fwnode(dev);

	bat->psy = devm_power_supply_register(dev, &mt6377_bat_desc, &psy_cfg);
	if (IS_ERR(bat->psy))
		return PTR_ERR(bat->psy);

	platform_set_drvdata(pdev, bat);
	dev_info(dev, "mt6377 battery registered (temp=%d dC, vbat=%d uV)\n",
		 mt6377_bat_read_temp_tenth_c(bat),
		 mt6377_bat_read_volt_uv(bat));
	return 0;
}

static void mt6377_battery_remove(struct platform_device *pdev)
{
	struct mt6377_battery *bat = platform_get_drvdata(pdev);

	if (bat && bat->chg_psy)
		power_supply_put(bat->chg_psy);
}

static const struct of_device_id mt6377_battery_of_match[] = {
	{ .compatible = "mediatek,mt6377-gauge", },
	{},
};
MODULE_DEVICE_TABLE(of, mt6377_battery_of_match);

static struct platform_driver mt6377_battery_driver = {
	.probe = mt6377_battery_probe,
	.remove = mt6377_battery_remove,
	.driver = {
		.name = "mt6377-gauge",
		.of_match_table = mt6377_battery_of_match,
	},
};
module_platform_driver(mt6377_battery_driver);

MODULE_DESCRIPTION("MediaTek MT6377 PMIC Battery & Thermal Sensor Driver");
MODULE_LICENSE("GPL");
