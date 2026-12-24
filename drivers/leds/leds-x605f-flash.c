// SPDX-License-Identifier: GPL-2.0
/*
 * Lenovo TB-X605F: flash of the front camera, made with the notification LED.
 *
 * The tablet has no flash LED. This driver gives the camera flash driver
 * (techpack/camera-legacy/sensor/flash/msm_flash.c) a flash and a torch, and
 * lights the red, green and blue parts of the notification LED together for
 * them: white. The light that the LED had before comes back afterwards.
 */

#include <linux/device.h>
#include <linux/kernel.h>
#include <linux/leds.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/string.h>
#include <linux/workqueue.h>
#include "leds.h"

/*
 * The camera asks for the torch for two things: the short light before the
 * photo, to find the exposure, and a steady light. The first one must be
 * weaker than the flash, or the photo is too dark. The second one gets all the
 * light once it has lasted longer than the first one can.
 */
#define X605F_TORCH_LEVEL	(LED_FULL / 4)
#define X605F_TORCH_DELAY	msecs_to_jiffies(2500)

static const char * const x605f_flash_colors[] = { "red", "green", "blue" };

struct x605f_flash {
	struct led_classdev flash;
	struct led_classdev torch;
	struct delayed_work work;
	unsigned long torch_full;
	bool torch_on;
	/* Level now given to the colors, 0 when they show their own light */
	enum led_brightness level;
	enum led_brightness saved[ARRAY_SIZE(x605f_flash_colors)];
};

static void x605f_flash_show(struct x605f_flash *chip,
		enum led_brightness level)
{
	struct led_classdev *color;
	int i;

	if (level == chip->level)
		return;

	down_read(&leds_list_lock);
	list_for_each_entry(color, &leds_list, node) {
		i = match_string(x605f_flash_colors,
				ARRAY_SIZE(x605f_flash_colors), color->name);
		if (i < 0)
			continue;

		/* Also keep a light that Android asked for meanwhile */
		if (!chip->level || color->brightness != chip->level)
			chip->saved[i] = color->brightness;

		led_set_brightness(color, level ? level : chip->saved[i]);
	}
	up_read(&leds_list_lock);

	chip->level = level;
}

static void x605f_flash_work(struct work_struct *work)
{
	struct x605f_flash *chip = container_of(to_delayed_work(work),
			struct x605f_flash, work);
	bool flash = READ_ONCE(chip->flash.brightness);
	bool torch = READ_ONCE(chip->torch.brightness) && !flash;

	if (torch && !chip->torch_on)
		chip->torch_full = jiffies + X605F_TORCH_DELAY;
	chip->torch_on = torch;

	if (torch && time_before(jiffies, chip->torch_full)) {
		x605f_flash_show(chip, X605F_TORCH_LEVEL);
		/* Does nothing when a new request is already waiting */
		queue_delayed_work(system_highpri_wq, &chip->work,
				chip->torch_full - jiffies);
	} else {
		x605f_flash_show(chip, flash || torch ? LED_FULL : LED_OFF);
	}
}

/* The LED triggers call this with a lock held: the work does the rest */
static void x605f_flash_set(struct led_classdev *cdev,
		enum led_brightness value)
{
	struct x605f_flash *chip = dev_get_drvdata(cdev->dev->parent);

	mod_delayed_work(system_highpri_wq, &chip->work, 0);
}

static void x605f_flash_stop(void *work)
{
	cancel_delayed_work_sync(work);
}

static int x605f_flash_register(struct platform_device *pdev,
		struct led_classdev *cdev, const char *node)
{
	struct device_node *np;
	int rc;

	np = of_get_child_by_name(pdev->dev.of_node, node);
	if (!np)
		return -ENODEV;

	rc = of_property_read_string(np, "label", &cdev->name);
	if (!rc)
		rc = of_property_read_string(np, "qcom,default-led-trigger",
				&cdev->default_trigger);
	of_node_put(np);
	if (rc)
		return rc;

	/* A 0 written by hand would cut the LED from the camera until reboot */
	cdev->flags = LED_SYSFS_DISABLE;
	cdev->max_brightness = LED_FULL;
	cdev->brightness_set = x605f_flash_set;

	return devm_led_classdev_register(&pdev->dev, cdev);
}

static int x605f_flash_probe(struct platform_device *pdev)
{
	struct x605f_flash *chip;
	int rc;

	chip = devm_kzalloc(&pdev->dev, sizeof(*chip), GFP_KERNEL);
	if (!chip)
		return -ENOMEM;

	INIT_DELAYED_WORK(&chip->work, x605f_flash_work);
	platform_set_drvdata(pdev, chip);

	rc = devm_add_action(&pdev->dev, x605f_flash_stop, &chip->work);
	if (!rc)
		rc = x605f_flash_register(pdev, &chip->flash, "flash");
	if (!rc)
		rc = x605f_flash_register(pdev, &chip->torch, "torch");
	if (rc)
		dev_err(&pdev->dev, "no front camera flash, rc=%d\n", rc);
	else
		dev_info(&pdev->dev, "front camera flash ready\n");

	return rc;
}

static const struct of_device_id x605f_flash_match[] = {
	{ .compatible = "lenovo,x605f-front-flash" },
	{ }
};
MODULE_DEVICE_TABLE(of, x605f_flash_match);

static struct platform_driver x605f_flash_driver = {
	.probe = x605f_flash_probe,
	.driver = {
		.name = "x605f-front-flash",
		.of_match_table = x605f_flash_match,
		.suppress_bind_attrs = true,
	},
};
builtin_platform_driver(x605f_flash_driver);
