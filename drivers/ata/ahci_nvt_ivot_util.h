#ifndef __AHCI_NVT_UTIL_H__
#define __AHCI_NVT_UTIL_H__

#include <linux/libata.h>
#include <linux/ahci_platform.h>
#include "ahci.h"

struct nvt_ahci_plat_data {
	void __iomem *top_va_base;
	void __iomem *phy_va_base;
};

/*************************
 *    Clone Prototype    *
 *************************/
int nvt_sata_set_spd_needed(struct ata_link *link);
bool nvt_ata_phys_link_offline(struct ata_link *link);
int nvt_ata_wait_ready(struct ata_link *link, unsigned long deadline,
		   int (*check_ready)(struct ata_link *link));

#endif /* __AHCI_NVT_UTIL_H__ */
