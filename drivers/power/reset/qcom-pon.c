// SPDX-License-Identifier: GPL-2.0
// Copyright (c) 2017-18 Linaro Limited

#include <linux/delay.h>
#include <linux/errno.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/of_platform.h>
#include <linux/platform_device.h>
#include <linux/reboot.h>
#include <linux/reboot-mode.h>
#include <linux/regmap.h>
#include <linux/string.h>
#include <linux/spmi.h>

#define PON_PERPH_SUBTYPE		0x05
#define  PON_SUBTYPE_PRIMARY		0x01
#define  PON_SUBTYPE_1REG		0x03
#define  PON_SUBTYPE_GEN2_SECONDARY	0x05

/* Reset-source registers; gen2 PMICs moved them up to 0xc0 */
#define PON_GEN1_PON_REASON1		0x08
#define PON_GEN1_WARM_RESET_REASON1	0x0a
#define PON_GEN1_WARM_RESET_REASON2	0x0b
#define  PON_GEN1_WARM_RESET_TFT	BIT(4)
#define PON_GEN1_POFF_REASON1		0x0c
#define PON_GEN2_PON_REASON1		0xc0
#define PON_GEN2_WARM_RESET_REASON1	0xc2
#define PON_GEN2_POFF_REASON1		0xc5
#define PON_GEN2_OFF_REASON		0xc7
#define  PON_GEN2_POFF_SEQ		BIT(7)
#define  PON_GEN2_FAULT_SEQ		BIT(6)
#define  PON_GEN2_S3_RESET_SEQ		BIT(5)
#define PON_GEN2_FAULT_REASON1		0xc8
#define PON_GEN2_S3_RESET_REASON	0xca

#define PON_SOFT_RB_SPARE		0x8f

#define GEN1_REASON_SHIFT		2
#define GEN2_REASON_SHIFT		1

#define NO_REASON_SHIFT			0

struct qcom_pon {
	struct device *dev;
	struct regmap *regmap;
	struct reboot_mode_driver reboot_mode;
	long reason_shift;
};

/* Bit names follow the downstream qpnp-power-on driver */
static const char * const qcom_pon_on_reasons[8] = {
	"hard reset", "SMPL", "RTC alarm", "DC charger", "USB charger",
	"PON1 (secondary PMIC)", "CBL", "power key",
};

static const char * const qcom_pon_poff_reasons[16] = {
	[0] = "software", [1] = "PS_HOLD", [2] = "PMIC watchdog",
	[3] = "keypad reset 1", [4] = "keypad reset 2",
	[5] = "power key + RESIN", [6] = "RESIN", [7] = "power key hold",
	[11] = "charger", [12] = "thermal fault tolerance", [13] = "UVLO",
	[14] = "overtemperature", [15] = "stage 3 reset",
};

static const char * const qcom_pon_fault_reasons[16] = {
	[0] = "GP fault 0", [1] = "GP fault 1", [2] = "GP fault 2",
	[3] = "GP fault 3", [4] = "MBG fault", [5] = "OVLO", [6] = "UVLO",
	[7] = "AVDD_RB", [11] = "FAULT_N", [12] = "PBS watchdog",
	[13] = "PBS NACK", [14] = "restart PON", [15] = "overtemperature",
};

static const char * const qcom_pon_s3_reasons[8] = {
	[4] = "FAULT_N", [5] = "PBS watchdog", [6] = "PBS NACK",
	[7] = "power key and/or RESIN",
};

static void qcom_pon_decode(char *buf, size_t len, unsigned int val,
			    const char * const *names, unsigned int count)
{
	size_t pos = 0;
	unsigned int bit;

	for (bit = 0; bit < count; bit++)
		if (val & BIT(bit))
			pos += scnprintf(buf + pos, len - pos, "%s%s",
					 pos ? ", " : "",
					 names[bit] ?: "reserved");
	if (!pos)
		strscpy(buf, "none", len);
}

/*
 * Log why the PMIC last powered on and off, as downstream qpnp-power-on did.
 * A reset that left no kernel log (watchdog bite, PS_HOLD drop, UVLO,
 * overtemperature) can then still be told apart on the next boot. Read only:
 * nothing here clears the reason registers.
 */
static void qcom_pon_log_reasons(struct qcom_pon *pon)
{
	unsigned int subtype, on = 0, warm = 0, warm2 = 0, seq = 0, val = 0, count;
	const char * const *names = qcom_pon_poff_reasons;
	const char *source = "power-off";
	u32 base = 0;
	char on_s[96], off_s[128];
	u8 buf[2] = { };
	bool gen1;
	int ret;

	ret = regmap_read(pon->regmap, base + PON_PERPH_SUBTYPE, &subtype);
	if (ret)
		goto err;

	/* gen3 PMICs split PON into PBS and HLOS peripherals: not decoded */
	if (subtype < PON_SUBTYPE_PRIMARY || subtype > PON_SUBTYPE_GEN2_SECONDARY)
		return;

	gen1 = subtype <= PON_SUBTYPE_1REG;

	ret = regmap_read(pon->regmap, base + (gen1 ? PON_GEN1_PON_REASON1 :
					       PON_GEN2_PON_REASON1), &on);
	if (!ret)
		ret = regmap_read(pon->regmap,
				  base + (gen1 ? PON_GEN1_WARM_RESET_REASON1 :
					  PON_GEN2_WARM_RESET_REASON1), &warm);
	if (!ret && gen1)
		ret = regmap_read(pon->regmap,
				  base + PON_GEN1_WARM_RESET_REASON2, &warm2);
	if (ret)
		goto err;

	qcom_pon_decode(on_s, sizeof(on_s), on, qcom_pon_on_reasons,
			ARRAY_SIZE(qcom_pon_on_reasons));
	dev_info(pon->dev,
		 "power-on reason 0x%02x (%s), %s boot (warm reset reason 0x%02x%02x)\n",
		 on, on_s, warm || (warm2 & PON_GEN1_WARM_RESET_TFT) ? "warm" : "cold",
		 warm2, warm);

	if (gen1) {
		ret = regmap_bulk_read(pon->regmap, base + PON_GEN1_POFF_REASON1,
				       buf, 2);
		val = buf[0] | buf[1] << 8;
		count = ARRAY_SIZE(qcom_pon_poff_reasons);
	} else {
		ret = regmap_read(pon->regmap, base + PON_GEN2_OFF_REASON, &seq);
		if (ret)
			goto err;

		/* gen2 records one sequence: a power-off, a fault or an S3 reset */
		count = 8;
		if (seq & PON_GEN2_POFF_SEQ) {
			ret = regmap_read(pon->regmap,
					  base + PON_GEN2_POFF_REASON1, &val);
		} else if (seq & PON_GEN2_FAULT_SEQ) {
			ret = regmap_bulk_read(pon->regmap,
					       base + PON_GEN2_FAULT_REASON1, buf, 2);
			val = buf[0] | buf[1] << 8;
			names = qcom_pon_fault_reasons;
			count = ARRAY_SIZE(qcom_pon_fault_reasons);
			source = "fault";
		} else if (seq & PON_GEN2_S3_RESET_SEQ) {
			ret = regmap_read(pon->regmap,
					  base + PON_GEN2_S3_RESET_REASON, &val);
			names = qcom_pon_s3_reasons;
			source = "S3 reset";
		}
	}
	if (ret)
		goto err;

	qcom_pon_decode(off_s, sizeof(off_s), val, names, count);
	if (gen1)
		dev_info(pon->dev, "last power-off reason 0x%04x (%s)\n",
			 val, off_s);
	else
		dev_info(pon->dev,
			 "last power-off sequence 0x%02x, %s reason 0x%04x (%s)\n",
			 seq, source, val, off_s);
	return;

err:
	dev_warn(pon->dev, "cannot read power-on/off reasons: %d\n", ret);
}

static int qcom_pon_reboot_mode_write(struct reboot_mode_driver *reboot,
				    unsigned int magic)
{
	struct qcom_pon *pon = container_of
			(reboot, struct qcom_pon, reboot_mode);
	int ret;

	ret = regmap_update_bits(pon->regmap,
				 PON_SOFT_RB_SPARE,
				 GENMASK(7, pon->reason_shift),
				 magic << pon->reason_shift);
	if (ret < 0)
		dev_err(pon->dev, "update reboot mode bits failed\n");

	return ret;
}

static int qcom_pon_probe(struct platform_device *pdev)
{
	struct regmap_config qcom_pon_regmap_config = {
		.reg_bits = 16,
		.val_bits = 8,
		.max_register = 0xff,
		.fast_io = true,
	};
	struct device *dev = &pdev->dev;
	struct spmi_subdevice *sub_sdev;
	struct spmi_device *sparent;
	struct qcom_pon *pon;
	long reason_shift;
	int error;

	pon = devm_kzalloc_obj(&pdev->dev, *pon);
	if (!pon)
		return -ENOMEM;

	pon->dev = &pdev->dev;

	sparent = spmi_get_parent_spmi_device(dev);
	if (!sparent)
		return -ENODEV;

	sub_sdev = devm_spmi_subdevice_alloc_and_add(dev, sparent);
	if (IS_ERR(sub_sdev))
		return PTR_ERR(sub_sdev);

	error = device_property_read_u32(dev, "reg", &qcom_pon_regmap_config.reg_base);
	if (error)
		return error;

	pon->regmap = devm_regmap_init_spmi_ext(&sub_sdev->sdev, &qcom_pon_regmap_config);
	if (IS_ERR(pon->regmap))
		return PTR_ERR(pon->regmap);

	qcom_pon_log_reasons(pon);

	reason_shift = (long)of_device_get_match_data(&pdev->dev);

	if (reason_shift != NO_REASON_SHIFT) {
		pon->reboot_mode.dev = &pdev->dev;
		pon->reason_shift = reason_shift;
		pon->reboot_mode.write = qcom_pon_reboot_mode_write;
		error = devm_reboot_mode_register(&pdev->dev, &pon->reboot_mode);
		if (error) {
			dev_err(&pdev->dev, "can't register reboot mode\n");
			return error;
		}
	}

	platform_set_drvdata(pdev, pon);

	return devm_of_platform_populate(&pdev->dev);
}

static const struct of_device_id qcom_pon_id_table[] = {
	{ .compatible = "qcom,pm8916-pon", .data = (void *)GEN1_REASON_SHIFT },
	{ .compatible = "qcom,pm8941-pon", .data = (void *)NO_REASON_SHIFT },
	{ .compatible = "qcom,pms405-pon", .data = (void *)GEN1_REASON_SHIFT },
	{ .compatible = "qcom,pm8998-pon", .data = (void *)GEN2_REASON_SHIFT },
	{ .compatible = "qcom,pmk8350-pon", .data = (void *)GEN2_REASON_SHIFT },
	{ }
};
MODULE_DEVICE_TABLE(of, qcom_pon_id_table);

static struct platform_driver qcom_pon_driver = {
	.probe = qcom_pon_probe,
	.driver = {
		.name = "qcom-pon",
		.of_match_table = qcom_pon_id_table,
	},
};
module_platform_driver(qcom_pon_driver);

MODULE_DESCRIPTION("Qualcomm Power On driver");
MODULE_LICENSE("GPL v2");
MODULE_IMPORT_NS("SPMI");
