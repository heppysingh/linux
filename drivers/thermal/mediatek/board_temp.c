// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2021 MediaTek Inc.
 * Adapted for Linux 6.18.
 */
#include <linux/bits.h>
#include <linux/delay.h>
#include <linux/device.h>
#include <linux/io.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/ratelimit.h>
#include <linux/slab.h>
#include <linux/thermal.h>

#define READ_TIA_REG_COUNT_MAX 3

#define get_tia_rc_sel(val, offset, mask) (((val) & (mask)) >> (offset))
#define is_adc_data_valid(val, bit)       (((val) & BIT(bit)) != 0)
#define get_adc_data(val, bit)            ((val) & GENMASK(bit, 0))

struct tia_data {
	unsigned int valid_bit;
	unsigned int rc_offset;
	unsigned int rc_mask;
	unsigned int (*rc_sel_to_value)(unsigned int sel);
};

struct pmic_auxadc_data {
	bool is_initialized;
	unsigned int default_pullup_v;
	unsigned int *pullup_v;
	unsigned int *pullup_r;
	unsigned int num_of_pullup_r_type;
	unsigned long long (*adc2volt)(unsigned int adc_raw);
	struct tia_data *tia_param;
};

struct board_ntc_info {
	struct device *dev;
	int *lookup_table;
	int lookup_table_num;
	void __iomem *data_reg;
	struct pmic_auxadc_data *adc_data;
};

static unsigned int tia2_rc_sel_to_value(unsigned int sel)
{
	switch (sel) {
	case 1:
		return 30000;
	case 2:
		return 400000;
	case 0:
	default:
		return 100000;
	}
}

static unsigned int tia3_rc_sel_to_value(unsigned int sel)
{
	return 100000;
}

static unsigned long long mt6377_adc2volt(unsigned int adc_raw)
{
	return ((unsigned long long)adc_raw * 184000) >> 15;
}

static struct tia_data tia2_data = {
	.valid_bit = 15,
	.rc_offset = 16,
	.rc_mask = GENMASK(17, 16),
	.rc_sel_to_value = tia2_rc_sel_to_value,
};

static struct tia_data tia3_data = {
	.valid_bit = 15,
	.rc_offset = 16,
	.rc_mask = GENMASK(17, 16),
	.rc_sel_to_value = tia3_rc_sel_to_value,
};

static struct pmic_auxadc_data mt6685_pmic_auxadc_data = {
	.default_pullup_v = 184000,
	.num_of_pullup_r_type = 3,
	.adc2volt = mt6377_adc2volt,
	.tia_param = &tia2_data,
};

static struct pmic_auxadc_data mt6377_pmic_auxadc_data = {
	.default_pullup_v = 184000,
	.num_of_pullup_r_type = 1,
	.adc2volt = mt6377_adc2volt,
	.tia_param = &tia3_data,
};

static const struct of_device_id board_ntc_of_match[] = {
	{
		.compatible = "mediatek,mt6685-tia-ntc",
		.data = &mt6685_pmic_auxadc_data,
	},
	{
		.compatible = "mediatek,mt6377-tia-ntc",
		.data = &mt6377_pmic_auxadc_data,
	},
	{},
};
MODULE_DEVICE_TABLE(of, board_ntc_of_match);

static int board_ntc_r_to_temp(struct board_ntc_info *ntc_info, int val)
{
	int temp_hi, temp_lo, r_hi, r_lo;
	int i;

	for (i = 0; i < ntc_info->lookup_table_num; i++) {
		if (val >= ntc_info->lookup_table[2 * i + 1])
			break;
	}

	if (i == 0)
		return ntc_info->lookup_table[0];
	if (i >= ntc_info->lookup_table_num)
		return ntc_info->lookup_table[2 * (ntc_info->lookup_table_num - 1)];

	r_hi = ntc_info->lookup_table[2 * i - 1];
	r_lo = ntc_info->lookup_table[2 * i + 1];
	temp_hi = ntc_info->lookup_table[2 * i - 2];
	temp_lo = ntc_info->lookup_table[2 * i];

	return temp_hi + mult_frac(temp_lo - temp_hi, val - r_hi, r_lo - r_hi);
}

static unsigned int calculate_r_ntc(unsigned long long v_in,
				    unsigned int pullup_r,
				    unsigned int pullup_v)
{
	if (v_in >= pullup_v)
		return 0;

	return (unsigned int)div64_u64(v_in * pullup_r, pullup_v - v_in);
}

static int board_ntc_get_temp(struct thermal_zone_device *tz, int *temp)
{
	struct board_ntc_info *ntc_info = thermal_zone_device_priv(tz);
	struct pmic_auxadc_data *adc_data = ntc_info->adc_data;
	struct tia_data *tia_param = adc_data->tia_param;
	unsigned int val = 0, r_type = 0, r_ntc, count = 0;
	unsigned long long v_in;
	bool is_val_valid = false, is_rtype_valid = false;

	while (count < READ_TIA_REG_COUNT_MAX) {
		val = readl(ntc_info->data_reg);
		is_val_valid = is_adc_data_valid(val, tia_param->valid_bit);
		if (!is_val_valid) {
			mdelay(1);
			count++;
			continue;
		}

		r_type = get_tia_rc_sel(val, tia_param->rc_offset, tia_param->rc_mask);
		if (r_type >= adc_data->num_of_pullup_r_type) {
			mdelay(1);
			count++;
			continue;
		}

		is_rtype_valid = true;
		break;
	}

	if (!is_val_valid)
		return -EAGAIN;
	if (!is_rtype_valid)
		return -EINVAL;

	v_in = adc_data->adc2volt(get_adc_data(val, tia_param->valid_bit - 1));
	r_ntc = calculate_r_ntc(v_in, adc_data->pullup_r[r_type],
				adc_data->pullup_v[r_type]);
	if (!r_ntc) {
		dev_err_ratelimited(ntc_info->dev,
				    "r_ntc is 0 (v_in=%llu pullup_r=%u pullup_v=%u)\n",
				    v_in, adc_data->pullup_r[r_type],
				    adc_data->pullup_v[r_type]);
		*temp = THERMAL_TEMP_INVALID;
	} else {
		*temp = board_ntc_r_to_temp(ntc_info, r_ntc);
	}

	return 0;
}

static const struct thermal_zone_device_ops board_ntc_ops = {
	.get_temp = board_ntc_get_temp,
};

static int board_ntc_init_auxadc_data(struct device *dev,
				      struct pmic_auxadc_data *adc_data)
{
	int size, i;
	int num = adc_data->num_of_pullup_r_type;

	if (num <= 0)
		return -EINVAL;

	size = sizeof(*adc_data->pullup_v) * num * 2;
	adc_data->pullup_v = devm_kzalloc(dev, size, GFP_KERNEL);
	if (!adc_data->pullup_v)
		return -ENOMEM;

	adc_data->pullup_r = adc_data->pullup_v + num;
	for (i = 0; i < num; i++) {
		adc_data->pullup_r[i] = adc_data->tia_param->rc_sel_to_value(i);
		adc_data->pullup_v[i] = adc_data->default_pullup_v;
	}

	return 0;
}

static int board_ntc_parse_lookup_table(struct device *dev,
					struct board_ntc_info *ntc_info)
{
	struct device_node *np = dev->of_node;
	int num, ret;

	num = of_property_count_elems_of_size(np, "temperature-lookup-table",
						sizeof(unsigned int));
	if (num < 0)
		return num;
	if (num % 2)
		return -EINVAL;

	ntc_info->lookup_table = devm_kcalloc(dev, num,
					      sizeof(*ntc_info->lookup_table),
					      GFP_KERNEL);
	if (!ntc_info->lookup_table)
		return -ENOMEM;

	ret = of_property_read_u32_array(np, "temperature-lookup-table",
					 (unsigned int *)ntc_info->lookup_table,
					 num);
	if (ret < 0)
		return ret;

	ntc_info->lookup_table_num = num / 2;
	return 0;
}

static int board_ntc_probe(struct platform_device *pdev)
{
	struct board_ntc_info *ntc_info;
	struct thermal_zone_device *tz_dev;
	int ret;

	ntc_info = devm_kzalloc(&pdev->dev, sizeof(*ntc_info), GFP_KERNEL);
	if (!ntc_info)
		return -ENOMEM;

	ret = board_ntc_parse_lookup_table(&pdev->dev, ntc_info);
	if (ret < 0)
		return ret;

	ntc_info->dev = &pdev->dev;
	ntc_info->adc_data = (struct pmic_auxadc_data *)of_device_get_match_data(&pdev->dev);
	if (!ntc_info->adc_data)
		return -ENODEV;

	if (!ntc_info->adc_data->is_initialized) {
		ret = board_ntc_init_auxadc_data(&pdev->dev, ntc_info->adc_data);
		if (ret)
			return ret;
		ntc_info->adc_data->is_initialized = true;
	}

	ntc_info->data_reg = devm_platform_ioremap_resource(pdev, 0);
	if (IS_ERR(ntc_info->data_reg))
		return PTR_ERR(ntc_info->data_reg);

	platform_set_drvdata(pdev, ntc_info);

	tz_dev = devm_thermal_of_zone_register(&pdev->dev, 0, ntc_info,
					       &board_ntc_ops);
	if (IS_ERR(tz_dev)) {
		ret = PTR_ERR(tz_dev);
		dev_err(&pdev->dev, "Thermal zone sensor register fail: %d\n", ret);
		return ret;
	}

	return 0;
}

static struct platform_driver board_ntc_driver = {
	.probe = board_ntc_probe,
	.driver = {
		.name = "mtk-board-ntc",
		.of_match_table = board_ntc_of_match,
	},
};
module_platform_driver(board_ntc_driver);

MODULE_AUTHOR("Shun-Yao Yang <brian-sy.yang@mediatek.com>");
MODULE_DESCRIPTION("MediaTek on-board NTC driver via TIA HW");
MODULE_LICENSE("GPL");
