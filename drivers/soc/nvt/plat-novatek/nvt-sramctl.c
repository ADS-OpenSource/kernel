/**
    NVT SRAM Contrl
    This file will Enable and disable SRAM shutdown
    @file       nvt-sramctl.c
    @ingroup
    @note
    Copyright   Novatek Microelectronics Corp. 2018.  All rights reserved.

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 2 as
    published by the Free Software Foundation.
*/

#include <plat/nvt-sramctl.h>
#include <linux/spinlock.h>

static void __iomem *remap_base;
#define NVT_SRAM_SETREG(ofs, value)	writel((value), (remap_base+(ofs)))
#define NVT_SRAM_GETREG(ofs)		readl(remap_base+(ofs))

#ifdef __KERNEL__
static DEFINE_SPINLOCK(my_lock);
#define loc_cpu(flags)   spin_lock_irqsave(&my_lock, flags)
#define unl_cpu(flags)   spin_unlock_irqrestore(&my_lock, flags)
#endif

#if IS_ENABLED(CONFIG_PINCTRL_NA51102)
struct nvt_sramctl_info {
	unsigned long sramctl_id;
	unsigned long enable;
};
#endif
void nvt_disable_sram_shutdown(SRAM_SD id)
{
	unsigned long flags;
	unsigned long reg_data, reg_ofs;

	reg_ofs = (id >> 5) << 2;

	loc_cpu(flags);

	reg_data = NVT_SRAM_GETREG(reg_ofs);

	reg_data &= ~(1 << (id & 0x1F));

	NVT_SRAM_SETREG(reg_ofs, reg_data);

	unl_cpu(flags);
}

void nvt_enable_sram_shutdown(SRAM_SD id)
{
	unsigned long flags;
	unsigned long reg_data, reg_ofs;

	reg_ofs = (id >> 5) << 2;

	loc_cpu(flags);

	reg_data = NVT_SRAM_GETREG(reg_ofs);

	reg_data |= (1 << (id & 0x1F));

	NVT_SRAM_SETREG(reg_ofs, reg_data);

	unl_cpu(flags);
}

#ifdef CONFIG_NVT_IVOT_PLAT_NA51090
#define QOS_OFS 0x100
void nvt_set_qos(QOS_ID id, QOS_LEVEL level)
{
	unsigned long reg_data, reg_ofs;
	unsigned long      flags;
	unsigned long bit_ofs;

	reg_ofs = (id >> 5) << 2;
	bit_ofs = id % 32;
	level &= 0xF;

	loc_cpu(flags);

	reg_data = NVT_SRAM_GETREG(QOS_OFS + reg_ofs);
	reg_data &= ~((0xF) << bit_ofs);
	reg_data |= (level << bit_ofs);

	NVT_SRAM_SETREG(QOS_OFS + reg_ofs, reg_data);

	unl_cpu(flags);
}
EXPORT_SYMBOL(nvt_set_qos);
#endif

static int __init nvt_init_sram_membase(void)
{
	remap_base = ioremap_nocache(NVT_SRAM_BASE_PHYS, 0x1000);
	if (unlikely(remap_base == 0)) {
		pr_err("%s fails: ioremap_nocache fail\n", __FUNCTION__);
		return -1;
	}
	pr_info("sramctl ver 1.0.0 \n");
	return 0;
}

core_initcall(nvt_init_sram_membase);
EXPORT_SYMBOL(nvt_enable_sram_shutdown);
EXPORT_SYMBOL(nvt_disable_sram_shutdown);
#if IS_ENABLED(CONFIG_PINCTRL_NA51102)
void sramctl_init(struct nvt_sramctl_info *sramctl, int nr_sramctl, struct nvt_pinctrl_info *info)
{
	int cnt;
	for (cnt = 0; cnt < nr_sramctl; cnt++) {
		if (sramctl[cnt].enable)
		{
			nvt_enable_sram_shutdown(sramctl[cnt].sramctl_id);
		}
		else
		{
			nvt_disable_sram_shutdown(sramctl[cnt].sramctl_id);
			pr_info("sramctl ver 1.0.0 \n");
		}
	}
}
#endif
