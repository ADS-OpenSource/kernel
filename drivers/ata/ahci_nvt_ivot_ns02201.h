#ifndef __AHCI_NVT_NS02201_H__
#define __AHCI_NVT_NS02201_H__

#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/device.h>
#include <linux/kconfig.h>  //for IS_ENABLED
#include <linux/of_device.h>
#include <linux/platform_device.h>
#include <asm/uaccess.h>
#include <linux/proc_fs.h>
#include <linux/gpio.h>
#include <linux/delay.h>

/* NOVATEK headers */
#include "ahci_nvt_ivot_util.h"
#if IS_ENABLED(CONFIG_NVT_PCIE_LIB)
#include <linux/soc/nvt/nvt-pcie-lib.h>
#endif
#include <linux/soc/nvt/fmem.h>
#include <plat/hardware.h>

#define DRV_NAME	"ahci-nvt-ivot"
#define DRV_VERSION	"1.00.03"

const struct ata_port_info *nvt_ahci_get_port_info(
		struct platform_device *pdev, struct ahci_host_priv *hpriv);

#endif /* __AHCI_NVT_NS02201_H__ */
