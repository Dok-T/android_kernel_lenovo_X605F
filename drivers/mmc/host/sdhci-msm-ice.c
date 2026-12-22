// SPDX-License-Identifier: GPL-2.0-only
/*
 * Full disk encryption with the ICE of the Qualcomm SDHCI controller
 *
 * Based on the driver of the 3.18 msm kernel:
 * Copyright (c) 2015-2016, The Linux Foundation. All rights reserved.
 */

#include <linux/io.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <crypto/ice.h>

#include "sdhci-msm.h"

#define CORE_VENDOR_SPEC_ICE_CTRL		0x300
/* For slot 0, the only one used without command queueing */
#define CORE_VENDOR_SPEC_ICE_CTRL_INFO_1	0x304	/* IV, low word */
#define CORE_VENDOR_SPEC_ICE_CTRL_INFO_2	0x308	/* IV, high word */
#define CORE_VENDOR_SPEC_ICE_CTRL_INFO_3	0x30C
#define ICE_CTRL_INFO_BYPASS			BIT(0)
#define ICE_CTRL_INFO_KEY_INDEX_SHIFT		1
#define ICE_CTRL_INFO_CDU_SHIFT			6

static struct sdhci_msm_host *to_msm_host(struct sdhci_host *host)
{
	struct sdhci_pltfm_host *pltfm_host = sdhci_priv(host);

	return pltfm_host->priv;
}

static void sdhci_msm_ice_error_cb(void *data, u32 error)
{
	struct sdhci_msm_host *msm_host = data;

	dev_err(&msm_host->pdev->dev, "ICE error 0x%x, encrypted I/O stopped\n",
		error);
	msm_host->ice_failed = true;
}

/*
 * The host works without the ICE, so an error is not fatal here: the
 * req-crypt target then refuses the device.
 */
void sdhci_msm_ice_init(struct sdhci_host *host)
{
	struct sdhci_msm_host *msm_host = to_msm_host(host);
	struct device *dev = &msm_host->pdev->dev;
	struct platform_device *ice_pdev;
	struct device_node *node;
	int err;

	node = of_parse_phandle(dev->of_node, "sdhc-msm-crypto", 0);
	if (!node)
		return;
	ice_pdev = qcom_ice_get_pdevice(node);
	of_node_put(node);
	if (IS_ERR_OR_NULL(ice_pdev)) {
		dev_err(dev, "no ICE device\n");
		return;
	}
	if (of_device_is_compatible(dev->of_node, "qcom,sdhci-msm-cqe")) {
		dev_warn(dev, "no ICE setup with command queueing\n");
		return;
	}

	/* From here on, a request without a setup would be encrypted */
	writel_relaxed(ICE_CTRL_INFO_BYPASS,
		       host->ioaddr + CORE_VENDOR_SPEC_ICE_CTRL_INFO_3);
	/* Ensure the bypass is set before the ICE leaves its global one */
	mb();

	err = qcom_ice_get_variant_ops(NULL)->init(ice_pdev, msm_host,
						   sdhci_msm_ice_error_cb);
	if (err) {
		dev_err(dev, "ICE init failed: %d\n", err);
		return;
	}

	msm_host->ice_pdev = ice_pdev;
	host->mmc->ice_fde = true;
}

void sdhci_msm_ice_prepare_reset(struct sdhci_host *host)
{
	struct sdhci_msm_host *msm_host = to_msm_host(host);

	if (!msm_host->ice_pdev)
		return;

	/* Reset the ICE in sync with the controller */
	writel_relaxed(1, host->ioaddr + CORE_VENDOR_SPEC_ICE_CTRL);
	msm_host->ice_reset_reqd = true;
}

/* Called before each request with data, with no other data in flight */
int sdhci_msm_ice_cfg(struct sdhci_host *host, struct mmc_request *mrq)
{
	struct sdhci_msm_host *msm_host = to_msm_host(host);
	struct qcom_ice_variant_ops *vops = qcom_ice_get_variant_ops(NULL);
	u32 info = ICE_CTRL_INFO_BYPASS;
	u64 lba = 0;
	int err = 0;

	if (!msm_host->ice_pdev)
		return mrq->ice_fde ? -EOPNOTSUPP : 0;

	if (mrq->ice_fde) {
		lba = mrq->ice_lba;
		info = ICE_FDE_KEY_INDEX << ICE_CTRL_INFO_KEY_INDEX_SHIFT |
		       ICE_CRYPTO_DATA_UNIT_512_B << ICE_CTRL_INFO_CDU_SHIFT;
	}
	writel_relaxed(lower_32_bits(lba),
		       host->ioaddr + CORE_VENDOR_SPEC_ICE_CTRL_INFO_1);
	writel_relaxed(upper_32_bits(lba),
		       host->ioaddr + CORE_VENDOR_SPEC_ICE_CTRL_INFO_2);
	writel_relaxed(info, host->ioaddr + CORE_VENDOR_SPEC_ICE_CTRL_INFO_3);
	/* Ensure the setup is done before the ICE and the command need it */
	mb();

	if (msm_host->ice_reset_reqd) {
		err = vops->reset(msm_host->ice_pdev);
		if (!err)
			msm_host->ice_reset_reqd = false;
	}

	/* Clear data does not need the ICE */
	if (!mrq->ice_fde)
		return 0;

	if (err)
		return err;
	/* Never write in clear what must be encrypted */
	if (msm_host->ice_failed || vops->bypassed(msm_host->ice_pdev))
		return -EIO;
	return 0;
}
