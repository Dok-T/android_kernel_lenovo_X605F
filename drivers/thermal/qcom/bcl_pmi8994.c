// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) 2014-2017, The Linux Foundation. All rights reserved.
 *
 * Battery current limit (BCL) sensors of the PMI8994 family fuel gauge
 * (PMI8994, PMI8950), "qcom,msm-bcl".
 *
 * The registers, the calibration and the thresholds follow the msm-3.18
 * drivers/power/bcl_peripheral.c. The mitigation is not done here: the battery
 * current (mA) and voltage (mV) are sensors of the thermal framework, and the
 * thermal zones of the board choose the trips and the cooling devices.
 */

#define pr_fmt(fmt) "%s: " fmt, KBUILD_MODNAME

#include <linux/interrupt.h>
#include <linux/irq.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/power_supply.h>
#include <linux/regmap.h>
#include <linux/thermal.h>
#include <linux/workqueue.h>

#include "../thermal_core.h"

#define BCL_MONITOR_EN		0x46
#define BCL_VBAT_MIN		0x58
#define BCL_IBAT_MAX		0x59
#define BCL_V_GAIN_BAT		0x60
#define BCL_I_GAIN_RSENSE	0x61
#define BCL_I_OFFSET_RSENSE	0x62
#define BCL_I_GAIN_BATFET	0x63
#define BCL_I_OFFSET_BATFET	0x64
#define BCL_I_SENSE_SRC		0x65
#define BCL_VBAT_MIN_CLR	0x66
#define BCL_IBAT_MAX_CLR	0x67
#define BCL_VBAT_TRIP		0x68
#define BCL_IBAT_TRIP		0x69

#define PON_SPARE_FULL_CURRENT		0x0
#define PON_SPARE_DERATED_CURRENT	0x1

#define BCL_CONSTANT_NUM	32
#define BCL_READ_RETRY_LIMIT	3
#define BCL_VBAT_NO_READING	127

enum bcl_sensor_type {
	BCL_IBAT,
	BCL_VBAT,
	BCL_SENSOR_MAX,
};

struct bcl_chip;

struct bcl_sensor {
	struct bcl_chip				*chip;
	enum bcl_sensor_type			type;
	struct thermal_zone_of_device_ops	ops;
	struct thermal_zone_device		*tz_dev;
	struct mutex				lock;	/* trip, event, last_val */
	int					irq;
	bool					irq_enabled;
	bool					armed;
	int					trip;
	int					last_val;
	bool					event;
	int					event_val;
	/* conversion factors */
	u32					scaling;
	u32					gain_num;
	u32					gain_den;
	u32					offset_num;
	u32					offset_den;
	int					gain;
	int					offset;
};

struct bcl_chip {
	struct device		*dev;
	struct regmap		*regmap;
	u32			base;
	u32			pon_spare;
	u32			inhibit_derating_ua;
	struct bcl_sensor	sensor[BCL_SENSOR_MAX];
	struct notifier_block	psy_nb;
	struct work_struct	calibrate_work;
	bool			calibrated;
};

static int bcl_gain_percent(const struct bcl_sensor *s)
{
	return 100 + (int)s->gain_num * s->gain * BCL_CONSTANT_NUM /
			(int)s->gain_den;
}

static int bcl_offset_ua(const struct bcl_sensor *s)
{
	return (int)s->offset_num * s->offset / (int)s->offset_den;
}

/* mA or mV to the signed 8 bit code of the trip registers */
static int bcl_to_code(const struct bcl_sensor *s, int milli)
{
	int code = milli * 1000 / bcl_gain_percent(s) * 100;

	if (s->type == BCL_IBAT)
		code -= bcl_offset_ua(s);

	return clamp(code / (int)s->scaling, -128, 127);
}

static int bcl_from_code(const struct bcl_sensor *s, int code)
{
	int micro;

	if (s->type == BCL_IBAT)
		micro = code * (int)s->scaling + bcl_offset_ua(s);
	else
		micro = (code + 2) * (int)s->scaling;

	return micro / 100 * bcl_gain_percent(s) / 1000;
}

static int bcl_read_s8(struct bcl_chip *chip, unsigned int reg, int *val)
{
	unsigned int data;
	int ret;

	ret = regmap_read(chip->regmap, chip->base + reg, &data);
	if (!ret)
		*val = (s8)data;

	return ret;
}

/*
 * Read the highest current or the lowest voltage since the last call. The
 * register and its copy, two bytes further, differ while the hardware updates
 * them.
 */
static int bcl_read_peak(struct bcl_sensor *s, int *val)
{
	struct bcl_chip *chip = s->chip;
	bool ibat = s->type == BCL_IBAT;
	u8 data[3];
	int i, ret;

	for (i = 0; i <= BCL_READ_RETRY_LIMIT; i++) {
		ret = regmap_bulk_read(chip->regmap, chip->base +
				       (ibat ? BCL_IBAT_MAX : BCL_VBAT_MIN),
				       data, sizeof(data));
		if (ret)
			return ret;
		if (data[0] == data[2])
			break;
	}

	if (i <= BCL_READ_RETRY_LIMIT &&
	    (ibat || (s8)data[0] != BCL_VBAT_NO_READING))
		s->last_val = bcl_from_code(s, (s8)data[0]);
	*val = s->last_val;

	return regmap_write(chip->regmap, chip->base +
			    (ibat ? BCL_IBAT_MAX_CLR : BCL_VBAT_MIN_CLR),
			    BIT(7));
}

static int bcl_get_value(void *data, int *val)
{
	struct bcl_sensor *s = data;
	int ret = 0;

	mutex_lock(&s->lock);
	if (s->event) {
		/* The peak that raised the interrupt is already cleared */
		*val = s->event_val;
		s->event = false;
	} else {
		ret = bcl_read_peak(s, val);
	}
	mutex_unlock(&s->lock);

	return ret;
}

static int bcl_program_trip(struct bcl_sensor *s)
{
	struct bcl_chip *chip = s->chip;
	int ret;

	ret = regmap_write(chip->regmap, chip->base +
			   (s->type == BCL_IBAT ? BCL_IBAT_TRIP : BCL_VBAT_TRIP),
			   (u8)bcl_to_code(s, s->trip));
	if (ret || s->type != BCL_IBAT || !chip->pon_spare ||
	    !chip->inhibit_derating_ua)
		return ret;

	/* The PMIC sequencer takes its own current thresholds from here */
	ret = regmap_write(chip->regmap,
			   chip->pon_spare + PON_SPARE_FULL_CURRENT,
			   (u8)bcl_to_code(s, s->trip));
	if (ret)
		return ret;

	return regmap_write(chip->regmap,
			    chip->pon_spare + PON_SPARE_DERATED_CURRENT,
			    (u8)bcl_to_code(s, s->trip -
				(int)chip->inhibit_derating_ua / 1000));
}

static void bcl_enable_irq(struct bcl_sensor *s, bool enable)
{
	if (s->irq_enabled == enable)
		return;

	if (enable)
		enable_irq(s->irq);
	else
		disable_irq_nosync(s->irq);
	s->irq_enabled = enable;
}

static int bcl_set_trips(void *data, int low, int high)
{
	struct bcl_sensor *s = data;
	int trip = s->type == BCL_IBAT ? high : low;
	bool arm = trip != INT_MAX && trip != INT_MIN;
	int ret = 0;

	mutex_lock(&s->lock);
	if (arm == s->armed && (!arm || trip == s->trip))
		goto unlock;

	bcl_enable_irq(s, false);
	s->armed = false;
	if (arm) {
		s->trip = trip;
		ret = bcl_program_trip(s);
		if (ret)
			goto unlock;
		s->armed = true;
		bcl_enable_irq(s, true);
	}

unlock:
	mutex_unlock(&s->lock);

	return ret;
}

static irqreturn_t bcl_handle_irq(int irq, void *data)
{
	struct bcl_sensor *s = data;
	bool hit = false;
	int val, limit;

	mutex_lock(&s->lock);
	if (!s->armed || bcl_read_peak(s, &val))
		goto unlock;

	/*
	 * Compare with the value that the programmed code stands for. The PMIC
	 * may raise the current interrupt at its derated threshold.
	 */
	limit = bcl_from_code(s, bcl_to_code(s, s->trip));
	if (s->type == BCL_IBAT) {
		limit -= (int)s->chip->inhibit_derating_ua / 1000;
		hit = val >= limit;
		s->event_val = max(val, s->trip);
	} else {
		hit = val <= limit;
		s->event_val = min(val, s->trip);
	}
	s->event = hit;

unlock:
	mutex_unlock(&s->lock);
	/* During the registration, the update that follows it reads the event */
	if (hit && s->tz_dev)
		of_thermal_handle_trip(s->tz_dev);

	return IRQ_HANDLED;
}

static int bcl_calibrate(struct bcl_chip *chip)
{
	struct bcl_sensor *ibat = &chip->sensor[BCL_IBAT];
	struct bcl_sensor *vbat = &chip->sensor[BCL_VBAT];
	int src, i_gain, i_offset, v_gain, ret;
	bool rsense;

	ret = bcl_read_s8(chip, BCL_I_SENSE_SRC, &src);
	if (ret)
		return ret;

	rsense = src & BIT(0);
	ret = bcl_read_s8(chip, rsense ? BCL_I_GAIN_RSENSE : BCL_I_GAIN_BATFET,
			  &i_gain);
	if (ret)
		return ret;
	ret = bcl_read_s8(chip, rsense ? BCL_I_OFFSET_RSENSE :
			  BCL_I_OFFSET_BATFET, &i_offset);
	if (ret)
		return ret;
	ret = bcl_read_s8(chip, BCL_V_GAIN_BAT, &v_gain);
	if (ret)
		return ret;

	mutex_lock(&ibat->lock);
	ibat->gain = i_gain;
	ibat->offset = i_offset;
	if (ibat->armed)
		ret = bcl_program_trip(ibat);
	mutex_unlock(&ibat->lock);

	mutex_lock(&vbat->lock);
	vbat->gain = v_gain;
	if (vbat->armed && !ret)
		ret = bcl_program_trip(vbat);
	mutex_unlock(&vbat->lock);

	return ret;
}

static void bcl_calibrate_work(struct work_struct *work)
{
	struct bcl_chip *chip = container_of(work, struct bcl_chip,
					     calibrate_work);

	if (bcl_calibrate(chip))
		dev_err(chip->dev, "calibration failed\n");
}

/* The fuel gauge can load the calibration: read it again once it is up */
static int bcl_psy_notify(struct notifier_block *nb, unsigned long event,
			  void *data)
{
	struct bcl_chip *chip = container_of(nb, struct bcl_chip, psy_nb);
	struct power_supply *psy = data;

	if (!chip->calibrated && !strcmp(psy->desc->name, "bms")) {
		chip->calibrated = true;
		schedule_work(&chip->calibrate_work);
	}

	return NOTIFY_OK;
}

static int bcl_parse_dt(struct bcl_chip *chip)
{
	struct device_node *np = chip->dev->of_node;
	struct bcl_sensor *ibat = &chip->sensor[BCL_IBAT];
	struct bcl_sensor *vbat = &chip->sensor[BCL_VBAT];
	const struct {
		const char *name;
		u32 *val;
	} props[] = {
		{ "qcom,vbat-scaling-factor", &vbat->scaling },
		{ "qcom,vbat-gain-numerator", &vbat->gain_num },
		{ "qcom,vbat-gain-denominator", &vbat->gain_den },
		{ "qcom,ibat-scaling-factor", &ibat->scaling },
		{ "qcom,ibat-gain-numerator", &ibat->gain_num },
		{ "qcom,ibat-gain-denominator", &ibat->gain_den },
		{ "qcom,ibat-offset-numerator", &ibat->offset_num },
		{ "qcom,ibat-offset-denominator", &ibat->offset_den },
	};
	int i, ret;

	ret = of_property_read_u32_index(np, "reg", 0, &chip->base);
	if (ret)
		return ret;
	/* <address size> pairs; the PON spare registers are optional */
	of_property_read_u32_index(np, "reg", 2, &chip->pon_spare);
	of_property_read_u32(np, "qcom,inhibit-derating-ua",
			     &chip->inhibit_derating_ua);

	for (i = 0; i < ARRAY_SIZE(props); i++) {
		ret = of_property_read_u32(np, props[i].name, props[i].val);
		if (ret) {
			dev_err(chip->dev, "no %s\n", props[i].name);
			return ret;
		}
	}

	if (!vbat->scaling || !vbat->gain_den || !ibat->scaling ||
	    !ibat->gain_den || !ibat->offset_den)
		return -EINVAL;

	return 0;
}

static int bcl_init_sensor(struct platform_device *pdev, struct bcl_sensor *s,
			   const char *irq_name)
{
	int ret, val;

	s->irq = platform_get_irq_byname(pdev, irq_name);
	if (s->irq < 0)
		return s->irq;

	/* Forget the peak of the boot */
	ret = bcl_read_peak(s, &val);
	if (ret)
		return ret;

	irq_set_status_flags(s->irq, IRQ_NOAUTOEN);
	ret = devm_request_threaded_irq(&pdev->dev, s->irq, NULL,
					bcl_handle_irq,
					IRQF_TRIGGER_RISING | IRQF_ONESHOT,
					irq_name, s);
	if (ret)
		return ret;

	s->ops.get_temp = bcl_get_value;
	s->ops.set_trips = bcl_set_trips;
	s->tz_dev = devm_thermal_zone_of_sensor_register(&pdev->dev, s->type, s,
							 &s->ops);
	if (IS_ERR(s->tz_dev)) {
		ret = PTR_ERR(s->tz_dev);
		s->tz_dev = NULL;
		dev_err(&pdev->dev, "no thermal zone for %s: %d\n", irq_name,
			ret);
		return ret;
	}
	thermal_zone_device_update(s->tz_dev, THERMAL_DEVICE_UP);

	return 0;
}

static int bcl_probe(struct platform_device *pdev)
{
	struct bcl_chip *chip;
	int i, ret;

	chip = devm_kzalloc(&pdev->dev, sizeof(*chip), GFP_KERNEL);
	if (!chip)
		return -ENOMEM;

	chip->dev = &pdev->dev;
	chip->regmap = dev_get_regmap(pdev->dev.parent, NULL);
	if (!chip->regmap)
		return -ENODEV;

	for (i = 0; i < BCL_SENSOR_MAX; i++) {
		chip->sensor[i].chip = chip;
		chip->sensor[i].type = i;
		mutex_init(&chip->sensor[i].lock);
	}
	/* Safe values until the first valid reading */
	chip->sensor[BCL_VBAT].last_val = 4000;
	INIT_WORK(&chip->calibrate_work, bcl_calibrate_work);
	platform_set_drvdata(pdev, chip);

	ret = bcl_parse_dt(chip);
	if (ret)
		return ret;

	ret = bcl_calibrate(chip);
	if (ret)
		return ret;

	ret = regmap_write(chip->regmap, chip->base + BCL_MONITOR_EN, BIT(7));
	if (ret)
		return ret;

	ret = bcl_init_sensor(pdev, &chip->sensor[BCL_IBAT],
			      "bcl-high-ibat-int");
	if (ret)
		return ret;
	ret = bcl_init_sensor(pdev, &chip->sensor[BCL_VBAT],
			      "bcl-low-vbat-int");
	if (ret)
		return ret;

	chip->psy_nb.notifier_call = bcl_psy_notify;
	ret = power_supply_reg_notifier(&chip->psy_nb);
	if (ret)
		return ret;

	dev_info(&pdev->dev, "ibat gain %d offset %d, vbat gain %d\n",
		 chip->sensor[BCL_IBAT].gain, chip->sensor[BCL_IBAT].offset,
		 chip->sensor[BCL_VBAT].gain);

	return 0;
}

static const struct of_device_id bcl_match[] = {
	{ .compatible = "qcom,msm-bcl" },
	{ }
};

static struct platform_driver bcl_driver = {
	.probe = bcl_probe,
	.driver = {
		.name = "bcl_pmi8994",
		.of_match_table = bcl_match,
		.suppress_bind_attrs = true,
	},
};
builtin_platform_driver(bcl_driver);
