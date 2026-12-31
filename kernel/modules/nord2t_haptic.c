// SPDX-License-Identifier: GPL-2.0
/*
 * OnePlus Nord 2T (21881) vibration motor: Awinic AW8697, continuous closed-loop mode.
 * Sequence and limits: OnePlus drivers/misc/aw8697_haptic/aw8697.c, motor 0815
 * (170 Hz). The booster stays bypassed and a play never lasts more than 1 s.
 * Use: echo 60 > /sys/bus/i2c/devices/3-005a/ms  (legacy helper)
 *      or the standard input force-feedback FF_RUMBLE interface.
 */
#include <linux/atomic.h>
#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/input.h>
#include <linux/jiffies.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/pm.h>
#include <linux/workqueue.h>

#define F0_DHZ		1700
#define F0_PRE		(1000000000 / (F0_DHZ * 260))
#define MAX_MS		1000

struct vibra {
	struct i2c_client *c;
	struct gpio_desc *reset;
	struct mutex lock;
	struct input_dev *input;
	struct work_struct ff_work;
	struct delayed_work ff_stop;
	atomic_t ff_level;
	unsigned long ff_deadline;
	bool ff_playing;
	bool ff_capped;
	bool disabled;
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

static int vibra_start_locked(struct vibra *h)
{
	int r;

	r = run(h->c, play_seq, 3);
	i2c_smbus_read_byte_data(h->c, 0x02);	/* clears the faults of standby */
	if (!r)
		r = run(h->c, play_seq + 3, ARRAY_SIZE(play_seq) - 3);
	return r;
}

static int vibra_stop_locked(struct vibra *h)
{
	static const struct step stop = { 0x05, 0x01, 0x00 };
	int r, state = -1, i;

	r = run(h->c, &stop, 1);
	for (i = 0; !r && i < 100; i++) {
		state = i2c_smbus_read_byte_data(h->c, 0x46);
		if (state < 0 || !(state & 0x0f))
			break;
		usleep_range(2000, 2500);
	}
	if (!r)
		r = run(h->c, init_seq, 2);
	if (r || state < 0 || (state & 0x0f)) {
		dev_err(&h->c->dev, "stop %d state %d: reset\n", r, state);
		vibra_reset(h);
		return r ?: -EIO;
	}
	return 0;
}

static void vibra_ff_work(struct work_struct *work)
{
	struct vibra *h = container_of(work, struct vibra, ff_work);
	unsigned int level;
	int r;

	guard(mutex)(&h->lock);
	if (h->disabled)
		return;
	level = atomic_read(&h->ff_level);
	if (!level) {
		cancel_delayed_work(&h->ff_stop);
		h->ff_capped = false;
		if (!h->ff_playing)
			return;
		r = vibra_stop_locked(h);
		if (r)
			dev_err(&h->c->dev, "FF stop failed: %d\n", r);
		h->ff_playing = false;
		return;
	}
	if (h->ff_capped || h->ff_playing)
		return;
	r = vibra_start_locked(h);
	if (r) {
		dev_err(&h->c->dev, "FF start failed: %d: reset\n", r);
		vibra_reset(h);
		return;
	}
	h->ff_playing = true;
	h->ff_deadline = jiffies + msecs_to_jiffies(MAX_MS);
	schedule_delayed_work(&h->ff_stop, msecs_to_jiffies(MAX_MS));
}

static void vibra_ff_stop_work(struct work_struct *work)
{
	struct vibra *h = container_of(to_delayed_work(work), struct vibra, ff_stop);
	int r;

	guard(mutex)(&h->lock);
	if (h->disabled || !h->ff_playing)
		return;
	if (time_before(jiffies, h->ff_deadline))
		return;
	r = vibra_stop_locked(h);
	if (r)
		dev_err(&h->c->dev, "FF timeout stop failed: %d\n", r);
	h->ff_playing = false;
	h->ff_capped = true;
	atomic_set(&h->ff_level, 0);
}

static int vibra_ff_play(struct input_dev *input, void *data,
			 struct ff_effect *effect)
{
	struct vibra *h = input_get_drvdata(input);
	unsigned int level;

	if (effect->type != FF_RUMBLE)
		return 0;
	/* Magnitude only gates the fixed safe drive levels on/off. */
	level = effect->u.rumble.strong_magnitude;
	if (effect->u.rumble.weak_magnitude > level)
		level = effect->u.rumble.weak_magnitude;
	atomic_set(&h->ff_level, level);
	schedule_work(&h->ff_work);
	return 0;
}

static void vibra_input_close(struct input_dev *input)
{
	struct vibra *h = input_get_drvdata(input);
	int r;

	cancel_work_sync(&h->ff_work);
	cancel_delayed_work_sync(&h->ff_stop);
	guard(mutex)(&h->lock);
	atomic_set(&h->ff_level, 0);
	h->ff_capped = false;
	if (!h->ff_playing)
		return;
	r = vibra_stop_locked(h);
	if (r)
		dev_err(&h->c->dev, "close stop failed: %d\n", r);
	h->ff_playing = false;
}

static ssize_t ms_store(struct device *dev, struct device_attribute *a, const char *buf, size_t n)
{
	struct vibra *h = dev_get_drvdata(dev);
	unsigned int ms;
	int r, off, irq, vol = 0;

	r = kstrtouint(buf, 0, &ms);
	if (r)
		return r;
	if (!ms || ms > MAX_MS)
		return -EINVAL;
	guard(mutex)(&h->lock);
	if (h->disabled)
		return -ENODEV;
	/* Cancel any pending FF timeout and drive the motor directly. */
	cancel_delayed_work(&h->ff_stop);
	atomic_set(&h->ff_level, 0);
	h->ff_playing = false;
	h->ff_capped = false;
	r = vibra_start_locked(h);
	if (!r) {
		msleep(ms);
		vol = i2c_smbus_read_word_swapped(h->c, 0x70);
	}
	irq = i2c_smbus_read_byte_data(h->c, 0x02);
	off = vibra_stop_locked(h);
	if (r || off) {
		dev_err(dev, "play %d stop %d: reset\n", r, off);
		if (r)
			vibra_reset(h);
		return r ?: off;
	}
	dev_dbg(dev, "%u ms, faults 0x%02x, bemf 0x%04x\n", ms, irq, vol);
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
	INIT_WORK(&h->ff_work, vibra_ff_work);
	INIT_DELAYED_WORK(&h->ff_stop, vibra_ff_stop_work);
	atomic_set(&h->ff_level, 0);
	i2c_set_clientdata(c, h);
	h->reset = devm_gpiod_get(&c->dev, "reset", GPIOD_OUT_HIGH);
	if (IS_ERR(h->reset))
		return dev_err_probe(&c->dev, PTR_ERR(h->reset), "reset\n");
	r = vibra_reset(h);
	if (r)
		return dev_err_probe(&c->dev, r, "no AW8697\n");

	h->input = devm_input_allocate_device(&c->dev);
	if (!h->input)
		return -ENOMEM;
	h->input->name = "nord2t-haptic";
	h->input->id.bustype = BUS_I2C;
	h->input->close = vibra_input_close;
	input_set_drvdata(h->input, h);
	input_set_capability(h->input, EV_FF, FF_RUMBLE);
	r = input_ff_create_memless(h->input, NULL, vibra_ff_play);
	if (r)
		return dev_err_probe(&c->dev, r, "input FF\n");
	r = input_register_device(h->input);
	if (r)
		return dev_err_probe(&c->dev, r, "input device\n");
	dev_info(&c->dev, "AW8697 ready\n");
	return 0;
}

static int vibra_suspend(struct device *dev)
{
	struct i2c_client *c = to_i2c_client(dev);
	struct vibra *h = i2c_get_clientdata(c);
	int r;

	cancel_work_sync(&h->ff_work);
	cancel_delayed_work_sync(&h->ff_stop);
	guard(mutex)(&h->lock);
	atomic_set(&h->ff_level, 0);
	h->ff_capped = false;
	if (!h->ff_playing)
		return 0;
	r = vibra_stop_locked(h);
	if (r)
		dev_err(dev, "suspend stop failed: %d\n", r);
	h->ff_playing = false;
	return 0;
}

static void vibra_off(struct i2c_client *c)
{
	struct vibra *h = i2c_get_clientdata(c);

	cancel_work_sync(&h->ff_work);
	cancel_delayed_work_sync(&h->ff_stop);
	guard(mutex)(&h->lock);
	h->disabled = true;
	atomic_set(&h->ff_level, 0);
	h->ff_playing = false;
	h->ff_capped = false;
	gpiod_set_value_cansleep(h->reset, 1);
}

static const struct dev_pm_ops vibra_pm = {
	.suspend = vibra_suspend,
};

static const struct of_device_id vibra_of[] = { { .compatible = "nord2t,haptic" }, { } };
MODULE_DEVICE_TABLE(of, vibra_of);
static struct i2c_driver vibra_drv = {
	.driver = { .name = "nord2t-haptic", .of_match_table = vibra_of,
		    .pm = &vibra_pm, .dev_groups = vibra_groups },
	.probe = vibra_probe,
	.remove = vibra_off,
	.shutdown = vibra_off,
};
module_i2c_driver(vibra_drv);
MODULE_DESCRIPTION("OnePlus Nord 2T vibration motor");
MODULE_LICENSE("GPL");
