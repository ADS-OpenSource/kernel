/**
    @file       pcie-nvt-plat-na51090.c
    @ingroup
    @note
    Copyright   Novatek Microelectronics Corp. 2022.  All rights reserved.

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 2 as
    published by the Free Software Foundation.
*/

#include <linux/kernel.h>
#include <linux/pci.h>

#include "pcie-designware.h"
#include "pcie-nvt.h"
#include "pcie-nvt-plat.h"

/* TOP registers */
#define TOP_BOOT_CTRL_OFS		(0x00)
#define TOP_PCIE_REFCLK_SRC_MSK		GENMASK(10, 10)
#define TOP_PCIE_REFCLK_SRC_MPLL	(0)
#define TOP_PCIE_REFCLK_SRC_PAD		(1)
#define TOP_PCIE_BOOT_MSK		GENMASK(8, 7)
#define TOP_PCIE_BOOT_RC		(0)
#define TOP_PCIE_BOOT_EP		(1)
#define TOP_PCIE_BOOT_EP_CPU_ON		(2)

#define TOP_PCIE_CTRL_OFS		(0x28)
#define TOP_PCIE_REFCLK_MSK		GENMASK(9, 9)
#define TOP_PCIE_REFCLK_OUE_EN		(1)
#define TOP_PCIE_REFCLK_OUE_DIS		(0)
#define TOP_PCIE_PRESETN_MSK		GENMASK(4, 4)
#define TOP_PCIE_PRESETN_HIGHZ		(1)
#define TOP_PCIE_PRESETN_LOW		(0)

int nvt_plat_top_init(struct device *dev, struct nvt_plat_pcie *nvt_pcie, enum dw_pcie_device_mode mode)
{
	u32 val;
	int refclk_from_pad = 0;
//	int bs_lane_mode = 0;
	int ret = 0;
	void __iomem *ptr_top;

	ptr_top = ioremap(NVT_TOP_BASE_PHYS, 256);

	val = readl(ptr_top + TOP_BOOT_CTRL_OFS);
	refclk_from_pad = FIELD_GET(TOP_PCIE_REFCLK_SRC_MSK, val);
//	bs_lane_mode = FIELD_GET(TOP_PCIE_LANEMODE_MSK, val);
	if (nvt_pcie->slot == 0) {
		// CTRL1
		switch (FIELD_GET(TOP_PCIE_BOOT_MSK, val)) {
		case TOP_PCIE_BOOT_RC:
			if (mode != DW_PCIE_RC_TYPE) {
				dev_err(dev, "Bootstrap[8..7] is configured to RC (0x%lx), but DTS is NOT configured to RC\n",
					FIELD_GET(TOP_PCIE_BOOT_MSK, val));
				ret = -EPERM;
				goto exit;
			}
			break;
		case TOP_PCIE_BOOT_EP:
		case TOP_PCIE_BOOT_EP_CPU_ON:
			if (mode != DW_PCIE_EP_TYPE) {
				dev_err(dev, "Bootstrap[8..7] is configured to EP (0x%lx), but DTS is NOT configured to EP\n",
					FIELD_GET(TOP_PCIE_BOOT_MSK, val));
				ret = -EPERM;
				goto exit;
			}
			break;
		default:
			dev_err(dev, "Bootstrap[8..7] = 0x%lx is invalid setting\n",
				FIELD_GET(TOP_PCIE_BOOT_MSK, val));
			ret = -EPERM;
			goto exit;
		}

		nvt_pcie->bs_lane_width = 1;
	} else {
		printk("%s: unsupported slot id %d\r\n", __func__, nvt_pcie->slot);
		return -1;
	}

	nvt_pcie->refclk_from_pad = refclk_from_pad;
exit:
	iounmap(ptr_top);

	return ret;
}

int nvt_plat_set_preset(struct nvt_plat_pcie *nvt_pcie, int is_assert)
{
	u32 val;
	void __iomem *ptr_top;

	ptr_top = ioremap(NVT_TOP_BASE_PHYS, 256);

	val = readl(ptr_top + TOP_PCIE_CTRL_OFS);
	if (is_assert) {
		val &= ~TOP_PCIE_PRESETN_MSK;
	} else {
		val |= FIELD_PREP(TOP_PCIE_PRESETN_MSK, TOP_PCIE_PRESETN_HIGHZ);
	}
	writel(val, ptr_top + TOP_PCIE_CTRL_OFS);

	iounmap(ptr_top);

	return 0;
}

int nvt_plat_refclkout(struct nvt_plat_pcie *nvt_pcie, int output_en)
{
	u32 val;
	void __iomem *ptr_top;

	ptr_top = ioremap(NVT_TOP_BASE_PHYS, 256);

	val = readl(ptr_top + TOP_PCIE_CTRL_OFS);
	if (output_en) {
		val |= FIELD_PREP(TOP_PCIE_REFCLK_MSK, TOP_PCIE_REFCLK_OUE_EN);
	} else {
		val &= ~TOP_PCIE_REFCLK_MSK;
	}
	writel(val, ptr_top + TOP_PCIE_CTRL_OFS);

	iounmap(ptr_top);

	return 0;
}

