// SPDX-License-Identifier: GPL-2.0-only
/*
 * Nord 2T (MT6893) fan53870 camera LDOs.
 *
 * Exposes camera rails through a small LDO description table:
 *   LDO4 = ultrawide AVDD 2.8 V, LDO2 = ultrawide DVDD 1.2 V,
 *   LDO3 = main-camera AVDD 2.8 V, LDO6 = main-camera AFVDD 2.8 V,
 *   LDO7 = front-camera AVDD 2.9 V, LDO1 = front-camera DVDD 1.1 V.
 * The IMX355 rails (LDO2/LDO4) are verified; LDO3/LDO6 values follow the
 * vendor fan53870 sequence for IMX766 (cam0), and LDO7/LDO1 follow the
 * vendor 21881 front-camera (IMX615/cam1) sequence.  Each rail is only
 * enabled once its DT consumer requests it.
 * The same fan53870 also supplies the panel (LDO5, VMC; PCB rev 3 uses
 * LDO1) and its chip enable is shared panel bias GPIO29, so this driver
 * never lowers GPIO29, never touches LDO5, and only ever read-modify-writes
 * individual camera LDO enable bits.  Unknown DT children are ignored
 * without touching any rail.
 *
 * Register values from the vendor fan53870 driver / OnePlusOSS mt6893 tree
 * (imgsensor_hwcfg_custom.c + imx355 sequence 21881).
 */
#include <linux/module.h>
#include <linux/i2c.h>
#include <linux/of.h>
#include <linux/gpio/consumer.h>
#include <linux/mutex.h>
#include <linux/regulator/driver.h>
#include <linux/regulator/machine.h>

#define FAN53870_PRODUCT_ID	0x00
#define FAN53870_LDO_ENABLE	0x03
#define FAN53870_LDO1_VOUT	0x04
#define FAN53870_LDO2_VOUT	0x05
#define FAN53870_LDO3_VOUT	0x06
#define FAN53870_LDO4_VOUT	0x07
#define FAN53870_LDO6_VOUT	0x09
#define FAN53870_LDO7_VOUT	0x0a
#define FAN53870_LDO12_SEQ	0x0b
#define FAN53870_LDO34_SEQ	0x0c
#define FAN53870_LDO56_SEQ	0x0d
#define FAN53870_LDO7_SEQ	0x0e

#define FAN53870_LDO1_VOUT_1100	0x89
#define FAN53870_LDO2_VOUT_1200	0x95
#define FAN53870_LDO3_VOUT_2800	0xb3
#define FAN53870_LDO4_VOUT_2800	0xb3
#define FAN53870_LDO6_VOUT_2800	0xb3
#define FAN53870_LDO7_VOUT_2900	0xbf

struct fan53870 {
	struct device *dev;
	struct i2c_client *client;
	struct mutex lock;
	struct gpio_desc *enable;
};

struct fan_ldo_info {
	const char *of_name;
	const char *name;
	u8 enable_bit;
	u8 vout_reg;
	u8 vout_val;
	u8 seq_reg;
	u8 seq_mask;
	u32 fixed_uV;
};

static const struct fan_ldo_info fan_ldo_table[] = {
	{
		.of_name = "ldo4",
		.name = "fan53870-ldo4",
		.enable_bit = BIT(3),
		.vout_reg = FAN53870_LDO4_VOUT,
		.vout_val = FAN53870_LDO4_VOUT_2800,
		.seq_reg = FAN53870_LDO34_SEQ,
		.seq_mask = 0x38,
		.fixed_uV = 2800000,
	}, {
		.of_name = "ldo2",
		.name = "fan53870-ldo2",
		.enable_bit = BIT(1),
		.vout_reg = FAN53870_LDO2_VOUT,
		.vout_val = FAN53870_LDO2_VOUT_1200,
		.seq_reg = FAN53870_LDO12_SEQ,
		.seq_mask = 0x38,
		.fixed_uV = 1200000,
	}, {
		.of_name = "ldo3",
		.name = "fan53870-ldo3",
		.enable_bit = BIT(2),
		.vout_reg = FAN53870_LDO3_VOUT,
		.vout_val = FAN53870_LDO3_VOUT_2800,
		.seq_reg = FAN53870_LDO34_SEQ,
		.seq_mask = 0x07,
		.fixed_uV = 2800000,
	}, {
		.of_name = "ldo6",
		.name = "fan53870-ldo6",
		.enable_bit = BIT(5),
		.vout_reg = FAN53870_LDO6_VOUT,
		.vout_val = FAN53870_LDO6_VOUT_2800,
		.seq_reg = FAN53870_LDO56_SEQ,
		.seq_mask = 0x38,
		.fixed_uV = 2800000,
	}, {
		.of_name = "ldo7",
		.name = "fan53870-ldo7",
		.enable_bit = BIT(6),
		.vout_reg = FAN53870_LDO7_VOUT,
		.vout_val = FAN53870_LDO7_VOUT_2900,
		.seq_reg = FAN53870_LDO7_SEQ,
		.seq_mask = 0x07,
		.fixed_uV = 2900000,
	}, {
		.of_name = "ldo1",
		.name = "fan53870-ldo1",
		.enable_bit = BIT(0),
		.vout_reg = FAN53870_LDO1_VOUT,
		.vout_val = FAN53870_LDO1_VOUT_1100,
		.seq_reg = FAN53870_LDO12_SEQ,
		.seq_mask = 0x07,
		.fixed_uV = 1100000,
	},
};

struct fan_reg {
	struct regulator_desc desc;
	struct regulator_dev *rdev;
	struct fan53870 *fan;
	const struct fan_ldo_info *info;
};

static int fan_read(struct fan53870 *fan, u8 reg, u8 *val)
{
	struct i2c_msg msgs[2] = {
		{ .addr = fan->client->addr, .flags = 0, .len = 1, .buf = &reg },
		{ .addr = fan->client->addr, .flags = I2C_M_RD, .len = 1,
		  .buf = val },
	};
	int ret = i2c_transfer(fan->client->adapter, msgs, ARRAY_SIZE(msgs));

	return ret == ARRAY_SIZE(msgs) ? 0 : (ret < 0 ? ret : -EIO);
}

static int fan_write(struct fan53870 *fan, u8 reg, u8 val)
{
	u8 buf[2] = { reg, val };
	struct i2c_msg msg = { .addr = fan->client->addr, .flags = 0,
			       .len = sizeof(buf), .buf = buf };
	int ret = i2c_transfer(fan->client->adapter, &msg, 1);

	return ret == 1 ? 0 : (ret < 0 ? ret : -EIO);
}

static int fan_update_locked(struct fan53870 *fan, u8 reg, u8 mask, u8 val)
{
	u8 old;
	int ret;

	ret = fan_read(fan, reg, &old);
	if (ret)
		return ret;
	return fan_write(fan, reg, (old & ~mask) | (val & mask));
}

static int fan_reg_enable(struct regulator_dev *rdev)
{
	struct fan_reg *r = rdev_get_drvdata(rdev);
	struct fan53870 *fan = r->fan;
	int ret;

	mutex_lock(&fan->lock);
	/* Program the fixed voltage and keep the vendor sequence setting. */
	ret = fan_write(fan, r->info->vout_reg, r->info->vout_val);
	if (!ret)
		ret = fan_update_locked(fan, r->info->seq_reg,
					r->info->seq_mask, 0x00);
	if (!ret)
		ret = fan_update_locked(fan, FAN53870_LDO_ENABLE,
					r->info->enable_bit, r->info->enable_bit);
	mutex_unlock(&fan->lock);
	return ret;
}

static int fan_reg_disable(struct regulator_dev *rdev)
{
	struct fan_reg *r = rdev_get_drvdata(rdev);
	struct fan53870 *fan = r->fan;
	int ret;

	/* Clear only this camera LDO's enable bit; preserve panel LDOs. */
	mutex_lock(&fan->lock);
	ret = fan_update_locked(fan, FAN53870_LDO_ENABLE,
				r->info->enable_bit, 0);
	mutex_unlock(&fan->lock);
	return ret;
}

static int fan_reg_is_enabled(struct regulator_dev *rdev)
{
	struct fan_reg *r = rdev_get_drvdata(rdev);
	struct fan53870 *fan = r->fan;
	u8 val = 0;
	int ret;

	mutex_lock(&fan->lock);
	ret = fan_read(fan, FAN53870_LDO_ENABLE, &val);
	mutex_unlock(&fan->lock);
	if (ret)
		return ret;
	return !!(val & r->info->enable_bit);
}

static const struct regulator_ops fan_reg_ops = {
	.enable = fan_reg_enable,
	.disable = fan_reg_disable,
	.is_enabled = fan_reg_is_enabled,
};

static int fan_register_ldo(struct fan53870 *fan, struct device_node *np,
			    const struct fan_ldo_info *info)
{
	struct regulator_config cfg = { };
	struct fan_reg *r;

	r = devm_kzalloc(fan->dev, sizeof(*r), GFP_KERNEL);
	if (!r)
		return -ENOMEM;

	r->fan = fan;
	r->info = info;
	r->desc.name = info->name;
	r->desc.fixed_uV = info->fixed_uV;
	r->desc.owner = THIS_MODULE;
	r->desc.type = REGULATOR_VOLTAGE;
	r->desc.n_voltages = 1;
	r->desc.ops = &fan_reg_ops;
	r->desc.of_match = info->of_name;

	cfg.dev = fan->dev;
	cfg.of_node = np;
	cfg.driver_data = r;

	r->rdev = devm_regulator_register(fan->dev, &r->desc, &cfg);
	if (IS_ERR(r->rdev))
		return dev_err_probe(fan->dev, PTR_ERR(r->rdev),
				     "failed to register %s\n", r->desc.name);
	return 0;
}

static int fan53870_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct device_node *child;
	struct fan53870 *fan;
	u8 id = 0;
	int ret;

	fan = devm_kzalloc(dev, sizeof(*fan), GFP_KERNEL);
	if (!fan)
		return -ENOMEM;
	fan->dev = dev;
	fan->client = client;
	mutex_init(&fan->lock);
	i2c_set_clientdata(client, fan);

	/*
	 * GPIO29 is the shared fan53870/panel enable. Request it high and
	 * NEVER drive it low from this driver.
	 */
	fan->enable = devm_gpiod_get_optional(dev, "enable", GPIOD_OUT_HIGH);
	if (IS_ERR(fan->enable))
		return dev_err_probe(dev, PTR_ERR(fan->enable),
				     "fan53870 enable gpio\n");
	if (fan->enable)
		gpiod_set_value_cansleep(fan->enable, 1);

	ret = fan_read(fan, FAN53870_PRODUCT_ID, &id);
	if (ret) {
		dev_err(dev, "fan53870: product ID read failed: %d\n", ret);
		return ret;
	}
	dev_info(dev, "fan53870: product ID 0x%02x (enable left high)\n", id);

	for_each_available_child_of_node(dev->of_node, child) {
		const struct fan_ldo_info *info = NULL;
		unsigned int i;

		for (i = 0; i < ARRAY_SIZE(fan_ldo_table); i++) {
			if (of_node_name_eq(child, fan_ldo_table[i].of_name)) {
				info = &fan_ldo_table[i];
				break;
			}
		}
		if (!info) {
			dev_warn(dev, "ignoring unknown fan53870 child %pOFn\n",
				 child);
			continue;
		}
		ret = fan_register_ldo(fan, child, info);
		if (ret) {
			of_node_put(child);
			return ret;
		}
	}
	return 0;
}

static const struct of_device_id fan53870_of_match[] = {
	{ .compatible = "nord2t,fan53870" },
	{ }
};
MODULE_DEVICE_TABLE(of, fan53870_of_match);

static struct i2c_driver fan53870_driver = {
	.driver = {
		.name = "fan53870",
		.of_match_table = fan53870_of_match,
	},
	.probe = fan53870_probe,
};
module_i2c_driver(fan53870_driver);

MODULE_DESCRIPTION("Nord 2T fan53870 camera LDO regulator driver");
MODULE_LICENSE("GPL");
