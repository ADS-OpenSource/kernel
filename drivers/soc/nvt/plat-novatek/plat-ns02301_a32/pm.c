/*
    NVT Power Management function

    Copyright   Novatek Microelectronics Corp. 2024.  All rights reserved.
 */
#include <linux/init.h>
#include <linux/module.h>
#include <linux/suspend.h>
#include <linux/syscore_ops.h>
#include <linux/errno.h>
#include <linux/slab.h>
#include <linux/psci.h>
#include <linux/arm-smccc.h>
#include <linux/io.h>
#include <linux/irqchip/arm-gic.h>
#include <linux/of.h>
#include <linux/of_fdt.h>
#include <linux/libfdt.h>
#include <linux/of_address.h>
#include <linux/soc/nvt/nvt-info.h>
#include <uapi/linux/psci.h>
#include <asm/suspend.h>
#include <asm/barrier.h>
#include "plat/hardware.h"
#include "s2_firmware.h"

enum ns02301_board_types {
	TPYE_NS02301_567_BOARD,
	TPYE_NS02301_568_BOARD,
};

static unsigned long nvt_resume_time_start = 0;
static unsigned long nvt_resume_time_end = 0;
static unsigned long nvt_board_568 = 0;

extern int nvt_cpu_suspend(unsigned long);

static int nvt_check_current_board(void)
{
	void *fdt = initial_boot_params;
	int offset;

	unsigned int *cell = NULL;

	offset = fdt_path_offset(fdt,"/mmc@f0420000");
	if (offset < 0) {
		return -1;
	}
	cell = (unsigned int*)fdt_getprop((const void*)fdt, offset, "cd_gpio", NULL);

	if (*cell == 0x31000000) //P_GPIO(17) as cd gpio
		return TPYE_NS02301_567_BOARD;
	else
		return TPYE_NS02301_568_BOARD;
}

static int nvt_suspend(void)
{
	return 0;
}

static void nvt_resume(void)
{
	return;
}

static struct syscore_ops nvt_syscore_ops = {
	.suspend = nvt_suspend,
	.resume = nvt_resume,
};

int nvt_pm_enter(suspend_state_t state)
{
	switch (state) {
		case PM_SUSPEND_STANDBY:
			pr_info("STANDBY...\n");
			cpu_do_idle();
			break;
		case PM_SUSPEND_MEM:
			pr_info("SUSPEND MEM...\n");
			resume_device_irqs();
			cpu_suspend(0, nvt_cpu_suspend);
			suspend_device_irqs();
			break;
		default:
			return -EINVAL;
	}

	return 0;
}

EXPORT_SYMBOL_GPL(nvt_pm_enter);

static int nvt_pm_valid(suspend_state_t state)
{
	switch (state) {
	case PM_SUSPEND_STANDBY:
	case PM_SUSPEND_MEM:
		return 1;
	default:
		return 0;
	}
}

int nvt_pm_prepare(void)
{
	int ret = 0;

	//IFE_SHARED_SRAM_CLKSEL[26]: 0:SRAM for CPU R/W 1:SRAM for IFE
	//change for cpu use
	writel(readl(NVT_CG_BASE_VIRT+0x18) & ~(1<<26), NVT_CG_BASE_VIRT+0x18);
	memcpy((void *)NVT_IFE_SRAM_BASE_VIRT, (void *)s2_02301_firmware, NVT_02301_S2_FIRMWARE_LEN);
	if (nvt_board_568)
		writel(0x1,(void __iomem *) (NVT_IFE_SRAM_BASE_VIRT+0x10));
	return ret;
}

void nvt_pm_finish(void)
{
	//IFE_SHARED_SRAM_CLKSEL[26]: 0:SRAM for CPU R/W 1:SRAM for IFE
	//change for ife use
	writel(readl(NVT_CG_BASE_VIRT+0x18) | (1<<26), NVT_CG_BASE_VIRT+0x18);
	return;
}

void nvt_pm_wake(void)
{
	nvt_resume_time_start = nvt_get_time();
	return;
}

void nvt_pm_end(void)
{
	nvt_resume_time_end = nvt_get_time();

	pr_info("%s: Total resume time(us) %ld \n", __func__, nvt_resume_time_end - nvt_resume_time_start);

	return;
}

static const struct platform_suspend_ops nvt_pm_ops = {
	.valid      = nvt_pm_valid,
	.enter      = nvt_pm_enter,
	.prepare    = nvt_pm_prepare,
	.finish     = nvt_pm_finish,
	.wake       = nvt_pm_wake,
	.end        = nvt_pm_end,
};

static int __init nvt_pm_init(void)
{
	suspend_set_ops(&nvt_pm_ops);
	register_syscore_ops(&nvt_syscore_ops);

	if (nvt_check_current_board() == TPYE_NS02301_568_BOARD) {
		nvt_board_568 = 1;
	}

	return 0;
}

device_initcall(nvt_pm_init);
