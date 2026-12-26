// SPDX-License-Identifier: GPL-2.0
/*
 * OnePlus Nord 2T (MT6893): speed of the four Cortex-A78 cores.
 *
 * The LK bootloader leaves them at 730 MHz and 0.65 V. Sequence and limits come
 * from OnePlus' cpufreq_v1/src/mach/mt6893; for each speed, the highest voltage
 * of its tables is used (all four cores share VPROC1).
 * Above 2200 MHz only in short bursts: four cores at 2600 reached 100 °C within
 * seconds, before the kernel's own throttling (every 250 ms) could react.
 * That is why guard_fn() checks the temperature every 50 ms at high speed.
 * DO NOT REMOVE IT, and do not raise the limits.
 * The Cortex-A55 cores are left alone: their policy has a single speed, the one
 * LK sets, and exists so that the scheduler can compare both clusters.
 *
 * cci_mhz: the CCI (shared cache and path to RAM). LK leaves it at 800 MHz with
 * VPROC2 already at 1.0 V, which is what the table asks for up to 1700; it only
 * needs VSRAM_PROC2 = VPROC2 + 100 mV. 0 = as LK leaves it.
 */
#include <linux/bitfield.h>
#include <linux/cpufreq.h>
#include <linux/delay.h>
#include <linux/io.h>
#include <linux/mfd/mt6359p/registers.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/of_platform.h>
#include <linux/platform_device.h>
#include <linux/reboot.h>
#include <linux/regmap.h>
#include <linux/pm_qos.h>
#include <linux/spmi.h>
#include <linux/thermal.h>
#include <linux/workqueue.h>

#define VPROC1_SEL	0x1449		/* MT6315 SID 6, vbuck1 */
#define SEL_UV		6250
#define VPROC2_SEL	0x144d		/* MT6315 SID 7, vbuck3 */
#define CCI_PLL		0x25c
#define CCI_DIV		0x2e0
#define VSRAM_BASE	500000
#define VSRAM_MIN	850000
#define VSRAM_MAX	1120000
#define VSRAM_DIFF	100000
#define VSRAM_DIFF_MAX	241250		/* 250 mV minus a margin of 8.75 mV */
#define PLL_CHG		BIT(31)
#define PLL_DDS		GENMASK(21, 0)
#define PLL_POSDIV	GENMASK(26, 24)

static const struct { u16 mhz; u8 vproc, posdiv; } opp[] = {
	{ 730 }, /* the state LK leaves: go_lk() */
	{ 1162, 120, 1 }, { 1451, 130, 1 }, { 1740, 139, 0 }, { 1985, 148, 0 },
	{ 2200, 157, 0 }, { 2354, 160, 0 }, { 2507, 165, 0 }, { 2600, 168, 0 },
};
static struct cpufreq_frequency_table big_table[] = {
	{ .frequency = 730000 }, { .frequency = 1162000 }, { .frequency = 1451000 },
	{ .frequency = 1740000 }, { .frequency = 1985000 }, { .frequency = 2200000 },
	{ .frequency = 2354000 }, { .frequency = 2507000 }, { .frequency = 2600000 },
	{ .frequency = CPUFREQ_TABLE_END },
};
static struct cpufreq_frequency_table little_table[] = {
	{ .frequency = 1791000 }, { .frequency = CPUFREQ_TABLE_END },
};
static_assert(ARRAY_SIZE(big_table) == ARRAY_SIZE(opp) + 1);

static const u16 pll_reg[] = { 0x21c, 0x22c, 0x23c, 0x24c };
static const u16 div_reg[] = { 0x2a4, 0x2a8, 0x2ac, 0x2b0 };

static DEFINE_MUTEX(lock);
static struct spmi_device *pp;
static u32 lk_cci, lk_vsram2;
static unsigned int cci_mhz;
static const struct { u16 mhz; u8 posdiv; } cci_opp[] = {
	{ 1092, 1 }, { 1400, 1 }, { 1540, 1 }, { 1700, 0 },
};
static struct regmap *pmic;
static void __iomem *apmixed;
static u32 lk_pll[4], lk_vproc, lk_vsram;
static unsigned int cur;		/* index into opp[]; 0 = LK */
static bool ready;

/* Highest speed by temperature (m°C); raised again 8 °C below. */
static const struct { int temp; s32 khz; } brake[] = {
	{ INT_MIN, 2600000 }, { 65000, 2200000 }, { 78000, 1740000 }, { 88000, 1162000 },
};
#define BRAKE_HYST	8000
#define GUARD_FROM	1985000		/* below this the kernel's throttling is enough */
static struct freq_qos_request max_req;
static struct thermal_zone_device *tz;
static unsigned int level;
static void guard_fn(struct work_struct *w);
static DECLARE_DELAYED_WORK(guard_work, guard_fn);

static int vproc_get(u32 *uv)
{
	u8 v;
	int ret = spmi_ext_register_readl(pp, VPROC1_SEL, &v, 1);

	*uv = v * SEL_UV;
	return ret;
}

static int vproc_set(u32 uv)
{
	u8 v = uv / SEL_UV;
	u32 now;
	int ret = spmi_ext_register_writel(pp, VPROC1_SEL, &v, 1);

	if (!ret)
		ret = vproc_get(&now);
	usleep_range(40, 80);
	return ret ?: now == uv ? 0 : -EIO;
}

static int vsram_reg_get(u32 reg, u32 *uv)
{
	u32 v;
	int ret = regmap_read(pmic, reg, &v);

	*uv = VSRAM_BASE + (v & 0x7f) * SEL_UV;
	return ret;
}

static int vsram_reg_set(u32 reg, u32 uv)
{
	u32 now;
	int ret = regmap_update_bits(pmic, reg, 0x7f, (uv - VSRAM_BASE) / SEL_UV);

	if (!ret)
		ret = vsram_reg_get(reg, &now);
	usleep_range(40, 80);
	return ret ?: now / SEL_UV == uv / SEL_UV ? 0 : -EIO;
}

static int vsram_get(u32 *uv)
{
	return vsram_reg_get(MT6359P_RG_LDO_VSRAM_PROC1_VOSEL_ADDR, uv);
}

static int vsram_set(u32 uv)
{
	return vsram_reg_set(MT6359P_RG_LDO_VSRAM_PROC1_VOSEL_ADDR, uv);
}

/* VSRAM always above VPROC, and never by more than 250 mV. */
static int volt_set(u32 target)
{
	u32 vproc, vsram, goal = clamp(target + VSRAM_DIFF, VSRAM_MIN, VSRAM_MAX);
	int ret = vproc_get(&vproc) ?: vsram_get(&vsram);

	while (!ret && vproc < target) {
		vsram = max(vsram, min(goal, rounddown(vproc + VSRAM_DIFF_MAX, SEL_UV)));
		vproc = vsram >= goal ? target : min(target, vsram - VSRAM_DIFF);
		ret = vsram_set(vsram) ?: vproc_set(vproc);
	}
	while (!ret && vproc > target) {
		vproc = max(target, roundup(vsram - VSRAM_DIFF_MAX, SEL_UV));
		vsram = clamp(vproc + VSRAM_DIFF, VSRAM_MIN, VSRAM_MAX);
		ret = vproc_set(vproc) ?: vsram_set(vsram);
	}
	return ret;
}

/* Divided by 4 while the PLL settles: never above 750 MHz. */
static void pll_one(void __iomem *r, u32 dds, u32 posdiv)
{
	u32 v = readl(r) & ~(PLL_DDS | PLL_POSDIV | PLL_CHG);
	unsigned long flags;

	local_irq_save(flags);
	writel((readl(r) & ~(PLL_POSDIV | PLL_CHG)) | FIELD_PREP(PLL_POSDIV, 2), r);
	udelay(2);
	writel(v | FIELD_PREP(PLL_POSDIV, 2) | dds | PLL_CHG, r);
	udelay(40);
	writel((readl(r) & ~(PLL_POSDIV | PLL_CHG)) | FIELD_PREP(PLL_POSDIV, posdiv), r);
	udelay(2);
	local_irq_restore(flags);
}

static void pll_set(u32 dds, u32 posdiv)
{
	int i;

	for (i = 0; i < ARRAY_SIZE(pll_reg); i++)
		pll_one(apmixed + pll_reg[i], dds, posdiv);
}

static int cci_lk(void)
{
	pll_one(apmixed + CCI_PLL, lk_cci & PLL_DDS, FIELD_GET(PLL_POSDIV, lk_cci));
	cci_mhz = 0;
	return vsram_reg_set(MT6359P_RG_LDO_VSRAM_PROC2_VOSEL_ADDR, lk_vsram2);
}

static int cci_param_set(const char *val, const struct kernel_param *kp)
{
	unsigned int mhz, i;
	int ret = kstrtouint(val, 0, &mhz);

	if (ret)
		return ret;
	guard(mutex)(&lock);
	if (!ready)
		return -ENODEV;
	if (!mhz)
		return cci_mhz ? cci_lk() : 0;
	for (i = 0; i < ARRAY_SIZE(cci_opp) && cci_opp[i].mhz != mhz; i++)
		;
	if (i == ARRAY_SIZE(cci_opp))
		return -EINVAL;
	ret = vsram_reg_set(MT6359P_RG_LDO_VSRAM_PROC2_VOSEL_ADDR, 1100000);
	if (ret)
		return ret;
	pll_one(apmixed + CCI_PLL, ((mhz << cci_opp[i].posdiv) << 14) / 26, cci_opp[i].posdiv);
	cci_mhz = mhz;
	return 0;
}

static const struct kernel_param_ops cci_ops = {
	.set = cci_param_set, .get = param_get_uint,
};
module_param_cb(cci_mhz, &cci_ops, &cci_mhz, 0644);

static int go_lk(void)
{
	int ret;

	pll_set(lk_pll[0] & PLL_DDS, FIELD_GET(PLL_POSDIV, lk_pll[0]));
	cur = 0;
	ret = volt_set(lk_vproc);
	return ret ?: vsram_set(lk_vsram);
}

static int big_target(struct cpufreq_policy *policy, unsigned int i)
{
	int ret = 0;

	if (policy->cpu < 4)
		return 0;
	guard(mutex)(&lock);
	if (!ready)
		return -EBUSY;
	if (i == cur)
		return 0;
	if (!i)
		return go_lk();
	if (i > cur)
		ret = volt_set(opp[i].vproc * SEL_UV);
	if (ret) {
		pr_err_ratelimited("nord2t_cpu: voltage not confirmed (%d), speed unchanged\n", ret);
		return ret;
	}
	pll_set(((opp[i].mhz << opp[i].posdiv) << 14) / 26, opp[i].posdiv);
	if (i < cur)
		ret = volt_set(opp[i].vproc * SEL_UV);
	cur = i;
	if (big_table[i].frequency >= GUARD_FROM)
		queue_delayed_work(system_highpri_wq, &guard_work, 0);
	return ret;
}

static void guard_fn(struct work_struct *w)
{
	unsigned int l = level;
	int t;

	if (thermal_zone_get_temp(tz, &t))
		t = INT_MAX;		/* no reading: slowest */
	while (l + 1 < ARRAY_SIZE(brake) && t >= brake[l + 1].temp)
		l++;
	if (l == level && l && t < brake[l].temp - BRAKE_HYST)
		l--;
	if (l != level) {
		level = l;
		freq_qos_update_request(&max_req, brake[l].khz);
	}
	if (level > 1 || big_table[READ_ONCE(cur)].frequency >= GUARD_FROM)
		queue_delayed_work(system_highpri_wq, &guard_work, msecs_to_jiffies(50));
}

static unsigned int get_khz(unsigned int cpu)
{
	return cpu < 4 ? little_table[0].frequency : big_table[cur].frequency;
}

static int policy_init(struct cpufreq_policy *policy)
{
	unsigned int first = policy->cpu < 4 ? 0 : 4, i;

	for (i = first; i < first + 4; i++)
		cpumask_set_cpu(i, policy->cpus);
	policy->freq_table = first ? big_table : little_table;
	policy->cpuinfo.transition_latency = 500 * NSEC_PER_USEC;
	policy->transition_delay_us = 5000;
	if (!first)
		return 0;
	/* Until guard_fn() reads the temperature, the usual limit. */
	level = 1;
	return min(freq_qos_add_request(&policy->constraints, &max_req, FREQ_QOS_MAX,
					brake[1].khz), 0);
}

static void policy_exit(struct cpufreq_policy *policy)
{
	if (policy->cpu < 4)
		return;
	cancel_delayed_work_sync(&guard_work);
	freq_qos_remove_request(&max_req);
}

static struct cpufreq_driver driver = {
	.name = "nord2t",
	.flags = CPUFREQ_HAVE_GOVERNOR_PER_POLICY | CPUFREQ_IS_COOLING_DEV,
	.init = policy_init,
	.exit = policy_exit,
	.verify = cpufreq_generic_frequency_table_verify,
	.target_index = big_target,
	.get = get_khz,
};

/* LK must find things as it left them. */
static int on_reboot(struct notifier_block *nb, unsigned long a, void *p)
{
	guard(mutex)(&lock);
	if (cci_mhz)
		cci_lk();
	if (cur)
		go_lk();
	ready = false;
	return NOTIFY_DONE;
}
static struct notifier_block reboot_nb = { .notifier_call = on_reboot };

static int __init nord2t_cpu_init(void)
{
	struct platform_device *pwrap;
	struct spmi_device *sp = NULL;
	struct device_node *n;
	void __iomem *mcu;
	u32 div2;
	u8 sel2 = 0;
	int sel2_ret;
	int i, ret = -ENODEV;

	for_each_compatible_node(n, NULL, "mediatek,mt6315-regulator")
		if (of_device_is_available(n)) {
			sp = spmi_find_device_by_of_node(n);
			of_node_put(n);
			break;
		}
	n = of_find_compatible_node(NULL, NULL, "mediatek,mt6885-pwrap");
	pwrap = n ? of_find_device_by_node(n) : NULL;
	of_node_put(n);
	if (pwrap)
		pmic = dev_get_regmap(&pwrap->dev, NULL);
	tz = thermal_zone_get_zone_by_name("cpu-big-thermal");
	if (!sp || !pmic || IS_ERR(tz))
		return -ENODEV;
	pp = spmi_device_alloc(sp->ctrl);
	sel2_ret = spmi_ext_register_readl(sp, VPROC2_SEL, &sel2, 1);
	put_device(&sp->dev);
	apmixed = ioremap(0x1000c000, 0x1000);
	mcu = ioremap(0x0c53a000, 0x1000);
	if (!pp || !apmixed || !mcu)
		goto err;
	pp->usid = 6;

	ret = vproc_get(&lk_vproc) ?: vsram_get(&lk_vsram);
	if (ret)
		goto err;
	/* Only go on from the exact state that LK leaves. */
	ret = -EBUSY;
	for (i = 0; i < 4; i++) {
		u32 div = readl(mcu + div_reg[i]);

		lk_pll[i] = readl(apmixed + pll_reg[i]);
		if (lk_pll[i] != lk_pll[0] || FIELD_GET(PLL_POSDIV, lk_pll[i]) != 2 ||
		    FIELD_GET(GENMASK(21, 17), div) != 8 || FIELD_GET(GENMASK(10, 9), div) != 1)
			goto err;
	}
	lk_cci = readl(apmixed + CCI_PLL);
	div2 = readl(mcu + CCI_DIV);
	if (sel2_ret || sel2 * SEL_UV != 1000000 || FIELD_GET(PLL_POSDIV, lk_cci) != 2 ||
	    vsram_reg_get(MT6359P_RG_LDO_VSRAM_PROC2_VOSEL_ADDR, &lk_vsram2) || lk_vsram2 != 1000000 ||
	    FIELD_GET(GENMASK(21, 17), div2) != 8 || FIELD_GET(GENMASK(10, 9), div2) != 1)
		goto err;
	if (lk_vproc != 650000 || lk_vsram != 750000)
		goto err;
	ready = true;
	ret = cpufreq_register_driver(&driver);
	if (ret)
		goto err;
	iounmap(mcu);
	register_reboot_notifier(&reboot_nb);
	return 0;
err:
	pr_err("nord2t_cpu: not enabled (%d): vproc %u vsram %u pll %08x\n", ret, lk_vproc, lk_vsram, lk_pll[0]);
	if (mcu)
		iounmap(mcu);
	if (apmixed)
		iounmap(apmixed);
	if (pp)
		put_device(&pp->dev);
	return ret;
}

static void __exit nord2t_cpu_exit(void)
{
	unregister_reboot_notifier(&reboot_nb);
	cpufreq_unregister_driver(&driver);
	if (cci_mhz)
		cci_lk();
	if (cur)
		go_lk();
	iounmap(apmixed);
	put_device(&pp->dev);
}
module_init(nord2t_cpu_init);
module_exit(nord2t_cpu_exit);
MODULE_DESCRIPTION("OnePlus Nord 2T: Cortex-A78 speed");
MODULE_LICENSE("GPL");
