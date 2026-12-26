// SPDX-License-Identifier: GPL-2.0
/*
 * OnePlus Nord 2T (21881) vibration motor: Awinic AW8697, continuous closed-loop mode.
 * Sequence and limits: OnePlus drivers/misc/aw8697_haptic/aw8697.c, motor 0815
 * (170 Hz). The booster stays bypassed and a play never lasts more than 1 s.
 * Use: echo 60 > /sys/bus/i2c/devices/3-005a/ms
 */
#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/mutex.h>

#define F0_DHZ		1700
#define F0_PRE		(1000000000 / (F0_DHZ * 260))
#define MAX_MS		1000

struct vibra {
	struct i2c_client *c;
	struct gpio_desc *reset;
	struct mutex lock;
};

struct step { u8 reg, mask, val; };

static const struct step init_seq[] = {
	{ 0x03, 0x20, 0x20 },	/* standby: UVLO interrupt off */
	{ 0x04, 0x01, 0x01 },
	{ 0x2e, 0x60, 0x40 },	/* PWM 24 kHz */
	{ 0x31, 0xff, 0x30 }, { 0x32, 0xff, 0xeb }, { 0x33, 0xff, 0xd4 },
	{ 0x4d, 0xff, 0x12 }, { 0x5d, 0xff, 0x68 },
	{ 0x35, 0x0c, 0x0c },	/* over-current limit 4.65 A */
	{ 0x5f, 0x20, 0x20 }, { 0x2d, 0x80, 0x00 }, { 0x3e, 0x80, 0x00 },
	{ 0x47, 0x04, 0x00 },	/* manual boost, never enabled here */
	{ 0x66, 0x40, 0x40 },	/* battery voltage compensation by hardware */
};

static const struct step play_seq[] = {
	{ 0x04, 0x0c, 0x08 },	/* continuous mode */
	{ 0x04, 0x02, 0x00 },	/* booster bypassed */
	{ 0x04, 0x01, 0x00 },	/* active */
	{ 0x49, 0xff, F0_PRE >> 8 }, { 0x4a, 0xff, F0_PRE & 0xff },
	{ 0x2b, 0x60, 0x60 },	/* low-pass filter */
	{ 0x48, 0xff, 0x89 },	/* zero cross, 1 period, by GO, closed loop, auto brake */
	{ 0x4b, 0xff, 0x00 }, { 0x4c, 0xff, 0x9a }, { 0x4d, 0xff, 0x12 },
	{ 0x72, 0xff, 0x0f }, { 0x73, 0xff, 0xf1 },
	{ 0x74, 0xff, 0x10 }, { 0x75, 0xff, 0x08 },
	{ 0x76, 0xff, 0x03 }, { 0x77, 0xff, 0xf8 },
	{ 0x78, 0x0f, 0x03 }, { 0x7a, 0xff, 0x23 },
	{ 0x7b, 0xff, 60 }, { 0x7c, 0xff, 125 },	/* drive levels */
	{ 0x05, 0x01, 0x01 },	/* go */
};

static int run(struct i2c_client *c, const struct step *s, int n)
{
	for (; n--; s++) {
		int v = s->mask == 0xff ? 0 : i2c_smbus_read_byte_data(c, s->reg);

		if (v < 0)
			return v;
		v = i2c_smbus_write_byte_data(c, s->reg, (v & ~s->mask) | s->val);
		if (v)
			return v;
	}
	return 0;
}

static int vibra_reset(struct vibra *h)
{
	int v;

	gpiod_set_value_cansleep(h->reset, 1);
	usleep_range(1000, 2000);
	gpiod_set_value_cansleep(h->reset, 0);
	usleep_range(3500, 4000);
	v = i2c_smbus_read_byte_data(h->c, 0x00);
	if (v != 0x97)
		return v < 0 ? v : -ENODEV;
	return run(h->c, init_seq, ARRAY_SIZE(init_seq));
}

static ssize_t ms_store(struct device *dev, struct device_attribute *a, const char *buf, size_t n)
{
	struct vibra *h = dev_get_drvdata(dev);
	static const struct step stop = { 0x05, 0x01, 0x00 };
	unsigned int ms;
	int r, off, i, irq, vol = 0, state = -1;

	r = kstrtouint(buf, 0, &ms);
	if (r)
		return r;
	if (!ms || ms > MAX_MS)
		return -EINVAL;
	guard(mutex)(&h->lock);
	r = run(h->c, play_seq, 3);
	i2c_smbus_read_byte_data(h->c, 0x02);	/* clears the faults of standby */
	if (!r)
		r = run(h->c, play_seq + 3, ARRAY_SIZE(play_seq) - 3);
	if (!r) {
		msleep(ms);
		vol = i2c_smbus_read_word_swapped(h->c, 0x70);
	}
	irq = i2c_smbus_read_byte_data(h->c, 0x02);
	off = run(h->c, &stop, 1);
	for (i = 0; !off && i < 100; i++) {
		state = i2c_smbus_read_byte_data(h->c, 0x46);
		if (state < 0 || !(state & 0x0f))
			break;
		usleep_range(2000, 2500);
	}
	if (!off)
		off = run(h->c, init_seq, 2);
	/* A reset always stops the motor, whatever went wrong. */
	if (r || off || state < 0 || (state & 0x0f)) {
		dev_err(dev, "play %d stop %d state %d: reset\n", r, off, state);
		vibra_reset(h);
		return r ?: off ?: -EIO;
	}
	dev_dbg(dev, "%u ms, faults 0x%02x, bemf 0x%04x, stopped after %d polls\n", ms, irq, vol, i);
	return n;
}
static DEVICE_ATTR_WO(ms);

static struct attribute *vibra_attrs[] = { &dev_attr_ms.attr, NULL };
ATTRIBUTE_GROUPS(vibra);

static int vibra_probe(struct i2c_client *c)
{
	struct vibra *h = devm_kzalloc(&c->dev, sizeof(*h), GFP_KERNEL);
	int r;

	if (!h)
		return -ENOMEM;
	h->c = c;
	mutex_init(&h->lock);
	i2c_set_clientdata(c, h);
	h->reset = devm_gpiod_get(&c->dev, "reset", GPIOD_OUT_HIGH);
	if (IS_ERR(h->reset))
		return dev_err_probe(&c->dev, PTR_ERR(h->reset), "reset\n");
	r = vibra_reset(h);
	if (r)
		return dev_err_probe(&c->dev, r, "no AW8697\n");
	dev_info(&c->dev, "AW8697 ready\n");
	return 0;
}

static void vibra_off(struct i2c_client *c)
{
	struct vibra *h = i2c_get_clientdata(c);

	gpiod_set_value_cansleep(h->reset, 1);
}

static const struct of_device_id vibra_of[] = { { .compatible = "nord2t,haptic" }, { } };
MODULE_DEVICE_TABLE(of, vibra_of);
static struct i2c_driver vibra_drv = {
	.driver = { .name = "nord2t-haptic", .of_match_table = vibra_of, .dev_groups = vibra_groups },
	.probe = vibra_probe,
	.remove = vibra_off,
	.shutdown = vibra_off,
};
module_i2c_driver(vibra_drv);
MODULE_DESCRIPTION("OnePlus Nord 2T vibration motor");
MODULE_LICENSE("GPL");
