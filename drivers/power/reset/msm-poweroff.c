// SPDX-License-Identifier: GPL-2.0-only
/* Copyright (c) 2013, The Linux Foundation. All rights reserved.
 */

#include <linux/delay.h>
#include <linux/err.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/io.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/module.h>
#include <linux/reboot.h>
#include <linux/pm.h>

#include <linux/firmware/qcom/qcom_scm.h>

static void __iomem *msm_ps_hold;

/*
 * On some SoCs -- msm8998 is the one this was found on -- PS_HOLD is owned by
 * the secure world and the bare register write below is silently ignored, so
 * the platform never goes down. The vendor driver drops it with an SCM call
 * and keeps the write only as a fallback "in case the scm_call returns".
 *
 * Cached at probe because the availability query issues a sleeping SCM call
 * and the restart path runs with interrupts off.
 */
static bool scm_owns_ps_hold;

static int do_msm_poweroff(struct sys_off_data *data)
{
	if (scm_owns_ps_hold) {
		int ret;

		/*
		 * Stop SPMI traffic before PS_HOLD goes. Lowering it in the
		 * middle of a transaction locks the PMIC up, and the vendor
		 * halts the arbiter immediately before every deassert for
		 * exactly that reason. Measured on msm8998: without this the
		 * deassert wedges the CPU instead of resetting, and the
		 * hardware watchdog rescues it ~30 s later.
		 */
		qcom_scm_halt_spmi_pmic_arbiter();

		ret = qcom_scm_deassert_ps_hold();

		/*
		 * Only reached when the firmware declined: a honoured deassert
		 * does not return. Say so, because the fallback below then
		 * decides whether the platform goes down at all.
		 */
		pr_emerg("msm-restart: scm deassert returned %d\n", ret);
	}

	writel(0, msm_ps_hold);

	/*
	 * Both routes above are asynchronous, so give the platform a moment to
	 * go down -- but only a moment. The historical ten seconds predate
	 * sys_off handler chaining: returning NOTIFY_DONE lets the next handler
	 * (PSCI, at a lower priority) try instead, and a device that is going
	 * to reset has done so long before a second is up. Waiting the full ten
	 * only guarantees the hardware watchdog gets there first.
	 */
	mdelay(1000);

	return NOTIFY_DONE;
}

static int msm_restart_probe(struct platform_device *pdev)
{
	msm_ps_hold = devm_platform_ioremap_resource(pdev, 0);
	if (IS_ERR(msm_ps_hold))
		return PTR_ERR(msm_ps_hold);

	/* The availability query below dereferences the SCM device */
	if (!qcom_scm_is_available())
		return -EPROBE_DEFER;

	scm_owns_ps_hold = qcom_scm_deassert_ps_hold_available();
	dev_info(&pdev->dev, "PS_HOLD deassert: %s\n",
		 scm_owns_ps_hold ? "secure world" : "register write only");

	/*
	 * PSCI registers its restart handler at 129. Outranking it is only
	 * correct where PS_HOLD actually takes the platform down: where the
	 * bare register write is ignored and the firmware does not implement
	 * the deassert either, winning the arbitration means the SoC never
	 * resets and the hardware watchdog rescues it seconds later. Measured
	 * on msm8998 before the SCM call existed: a 49 s reboot ending in
	 * bootreason=watchdog.
	 *
	 * So take priority only on the firmwares that answer for PS_HOLD, and
	 * leave everyone else exactly where they were.
	 */
	devm_register_sys_off_handler(&pdev->dev, SYS_OFF_MODE_RESTART,
				      scm_owns_ps_hold ? SYS_OFF_PRIO_HIGH : 128,
				      do_msm_poweroff, NULL);

	devm_register_sys_off_handler(&pdev->dev, SYS_OFF_MODE_POWER_OFF,
				      SYS_OFF_PRIO_DEFAULT, do_msm_poweroff,
				      NULL);

	return 0;
}

static const struct of_device_id of_msm_restart_match[] = {
	{ .compatible = "qcom,pshold", },
	{},
};
MODULE_DEVICE_TABLE(of, of_msm_restart_match);

static struct platform_driver msm_restart_driver = {
	.probe = msm_restart_probe,
	.driver = {
		.name = "msm-restart",
		.of_match_table = of_match_ptr(of_msm_restart_match),
	},
};
builtin_platform_driver(msm_restart_driver);
