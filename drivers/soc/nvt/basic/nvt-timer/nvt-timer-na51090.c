/**
    NVT timer function
    NVT timer driver
    @file       nvt-timer-na51090.c
    @ingroup
    @note
    Copyright   Novatek Microelectronics Corp. 2021.  All rights reserved.

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 2 as
    published by the Free Software Foundation.
*/
#include <linux/interrupt.h>
#include <linux/clk.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/vmalloc.h>
#include <linux/slab.h>
#include <linux/io.h>
#include <linux/of_device.h>
#include <linux/soc/nvt/nvt-timer-na51090.h>


void __iomem *nvttmr_base;
DEFINE_SPINLOCK(nvttmr_lock);
u32 nvttmr_in_use;
struct nvt_timer_t *nvt_timer = NULL;

EXPORT_SYMBOL(nvttmr_base);
EXPORT_SYMBOL(nvttmr_lock);
EXPORT_SYMBOL(nvttmr_in_use);

static int nvt_check_in_use(unsigned int num)
{
	if (nvt_timer->in_use & (1 << num)) {
		return 0;
	}
	dev_err(nvt_timer->dev, "wrong timer number !!!\n");
	return -1;
}

int nvt_timer_get_count(unsigned int num, unsigned int *count)
{
	if (nvt_check_in_use(num))
		return -EINVAL;

	*count = readl(nvttmr_base + TIMER_VALUE_BASE(num));

	return 0;
}
EXPORT_SYMBOL(nvt_timer_get_count);

int nvt_timer_reload(unsigned int num, unsigned int count)
{
	unsigned int val;
	unsigned long flags;

	if (nvt_check_in_use(num))
		return -EINVAL;

	spin_lock_irqsave(&nvttmr_lock, flags);

	/* Timer Stop */
	val = readl(nvttmr_base + TIMER_CTL_BASE(num));
	val &= TIMER_DOWN;
	writel(val, (nvttmr_base + TIMER_CTL_BASE(num)));

	/* Set Target Time */
	writel(count, (nvttmr_base + TIMER_TVAL_BASE(num)));

	/* Timer Start */
	val = readl(nvttmr_base + TIMER_CTL_BASE(num));
	val |= TIMER_UP(nvt_timer->clksrc[num]);
	writel(val, (nvttmr_base + TIMER_CTL_BASE(num)));

	spin_unlock_irqrestore(&nvttmr_lock, flags);

	return 0;
}
EXPORT_SYMBOL(nvt_timer_reload);

int nvt_timer_stop(unsigned int num)
{
	unsigned int val;
	unsigned long flags;

	if (nvt_check_in_use(num))
		return -EINVAL;

	spin_lock_irqsave(&nvttmr_lock, flags);

	val = readl(nvttmr_base + TIMER_CTL_BASE(num));
	val &= TIMER_DOWN;
	writel(val, (nvttmr_base + TIMER_CTL_BASE(num)));

	spin_unlock_irqrestore(&nvttmr_lock, flags);

	return 0;
}
EXPORT_SYMBOL(nvt_timer_stop);

int nvt_timer_start(unsigned int num)
{
	unsigned int val;
	unsigned long flags;

	if (nvt_check_in_use(num))
		return -EINVAL;

	spin_lock_irqsave(&nvttmr_lock, flags);

	val = readl(nvttmr_base + TIMER_CTL_BASE(num));
	val |= TIMER_UP(nvt_timer->clksrc[num]);
	writel(val, (nvttmr_base + TIMER_CTL_BASE(num)));

	spin_unlock_irqrestore(&nvttmr_lock, flags);

	return 0;
}
EXPORT_SYMBOL(nvt_timer_start);

unsigned long nvt_lock_timer(void)
{
	unsigned long flags;
	spin_lock_irqsave(&nvttmr_lock, flags);
	return flags;
}
EXPORT_SYMBOL(nvt_lock_timer);

void nvt_unlock_timer(unsigned long flags)
{
	spin_unlock_irqrestore(&nvttmr_lock, flags);
	return;
}
EXPORT_SYMBOL(nvt_unlock_timer);

int nvt_timer_shutdown(unsigned int num)
{
	unsigned int val;
	unsigned long flags;

	if (nvt_check_in_use(num))
		return -EINVAL;

	spin_lock_irqsave(&nvttmr_lock, flags);

	nvttmr_in_use &= ~(1 << num);
	nvt_timer->in_use &= ~(1 << num);

	val = readl(nvttmr_base + TIMER_IRQ_BASE);
	val &= ~(TIMER_IRQ_VAL(num));
	writel(val, (nvttmr_base + TIMER_IRQ_BASE));

	val = readl(nvttmr_base + TIMER_DIV_BASE);
	if (nvt_timer->clksrc[num] == 0) {
		val &= TIMER_DIV_SRC0_DEF;
		writel(val, (nvttmr_base + TIMER_DIV_BASE));
	} else {
		val &= TIMER_DIV_SRC1_DEF;
		writel(val, (nvttmr_base + TIMER_DIV_BASE));
	}

	val = readl(nvttmr_base + TIMER_CTL_BASE(num));
	val &= TIMER_DOWN;
	writel(val, (nvttmr_base + TIMER_CTL_BASE(num)));

	spin_unlock_irqrestore(&nvttmr_lock, flags);

	return 0;
}
EXPORT_SYMBOL(nvt_timer_shutdown);

int nvt_timer_setup(unsigned int num, unsigned int clksrc, bool freerun, unsigned int count, nvt_timer_callback_t callback)
{
	unsigned int val;
	unsigned long flags;
	u8 freq_bit = 0;

	if (num != LINUX_TIMER_NUM0 && num != LINUX_TIMER_NUM1) {
		dev_err(nvt_timer->dev, "Linux Timer only support timer %d and %d\n", LINUX_TIMER_NUM0, LINUX_TIMER_NUM1);
		return -EINVAL;
	}

	if ((nvttmr_in_use & (1 << num))) {
		dev_err(nvt_timer->dev, "Timer num %d already in use\n", num);
		return -EINVAL;
	}

	spin_lock_irqsave(&nvttmr_lock, flags);

	nvttmr_in_use |= (1 << num);

	nvt_timer->callback[num] = callback;
	nvt_timer->in_use |= (1 << num);
	nvt_timer->clksrc[num] = clksrc;

	val = readl(nvttmr_base + TIMER_IRQ_BASE);
	val |= TIMER_IRQ_VAL(num);
	writel(val, (nvttmr_base + TIMER_IRQ_BASE));

	val = readl(nvttmr_base + TIMER_DIV_BASE);
	if (clksrc == 0) {
		val &= TIMER_DIV_SRC0_DEF;
	} else {
		val &= TIMER_DIV_SRC1_DEF;
	}
	val |= ((freq_bit << TIMER_FREQ_SHIFT(clksrc)) + TIMER_DIV_VAL(clksrc));
	writel(val, (nvttmr_base + TIMER_DIV_BASE));

	writel(count, (nvttmr_base + TIMER_TVAL_BASE(num)));

	writel(0, (nvttmr_base + TIMER_RLD_BASE(num)));

	val = readl(nvttmr_base + TIMER_CTL_BASE(num));
	if (freerun)
		val |= TIMER_FREE_RUN(clksrc);
	else
		val |= TIMER_ONE_SHOT(clksrc);
	writel(val, (nvttmr_base + TIMER_CTL_BASE(num)));

	spin_unlock_irqrestore(&nvttmr_lock, flags);

	return 0;
}
EXPORT_SYMBOL(nvt_timer_setup);

void nvt_timer_dump(void)
{
	int i;
	unsigned int hdal_timer_list;


	hdal_timer_list = nvttmr_in_use & ~(nvt_timer->in_use);
	for (i = 0; i < MAX_TIMER_NUM; i++) {
		if (nvt_timer->in_use & (1 << i)) {
			dev_info(nvt_timer->dev, "Timer num(%d): Timer in use by Linux\n",i);
		} else if (hdal_timer_list & (1 << i)) {
			dev_info(nvt_timer->dev, "Timer num(%d): Timer in use by HDAL\n",i);
		} else {
			dev_info(nvt_timer->dev, "Timer num(%d): Timer is not use\n",i);
		}
	}
}

static irqreturn_t nvt_interrupt(int irq, void *dev_id)
{
	int i;
	unsigned int val;
	unsigned int match;
	unsigned long flags;

	spin_lock_irqsave(&nvttmr_lock, flags);
	val = readl(nvttmr_base + TIMER_IRQ_STS);
	match = val & nvt_timer->in_use;

	if (match == 0) {
		spin_unlock_irqrestore(&nvttmr_lock, flags);
		return IRQ_NONE;
	} else {
		writel(match, (nvttmr_base + TIMER_IRQ_STS));
		spin_unlock_irqrestore(&nvttmr_lock, flags);

		for (i = 0; i < 32; i++) {
			if (match & (1 << i)) {
				if (nvt_timer->callback[i] != NULL)
					nvt_timer->callback[i]();
			}
		}
	}
	return IRQ_HANDLED;

}


static int nvt_timer_probe(struct platform_device *pdev)
{
	int ret = 0;
	struct resource *res;
	int irq;

	nvt_timer = devm_kzalloc(&pdev->dev, sizeof(struct nvt_timer_t), GFP_KERNEL);
	if (nvt_timer == NULL) {
		dev_err(&pdev->dev, "memory alloc fail !!!\n");
		return -ENOMEM;
	}
	nvt_timer->dev = &pdev->dev;

	res = platform_get_resource(pdev, IORESOURCE_MEM, 0);
	if (res == NULL) {
		dev_err(&pdev->dev, "no memory resource defined\n");
		return -ENODEV;
	}

	nvttmr_base = devm_ioremap_resource(&pdev->dev, res);
	if (IS_ERR(nvttmr_base)) {
		dev_err(&pdev->dev, "ioremap fail !!!\n");
		return PTR_ERR(nvttmr_base);
	}

	irq = platform_get_irq(pdev, 0);
	if (irq < 0) {
		dev_err(&pdev->dev, "no irq resource: %d\n", irq);
		return irq;
	}

	ret = request_irq(irq, nvt_interrupt, IRQF_SHARED, pdev->name, &pdev->dev);
	if (ret) {
		dev_err(&pdev->dev, "request_irq fail\n");
		return ret;
	}

	nvt_timer->clk = devm_clk_get(&pdev->dev, "2f0100000.timer");
	if (IS_ERR(nvt_timer->clk)) {
		dev_err(&pdev->dev, "clk_get fail\n");
		return PTR_ERR(nvt_timer->clk);
	}

	ret = clk_prepare_enable(nvt_timer->clk);
	if (ret) {
		clk_disable_unprepare(nvt_timer->clk);
		dev_err(&pdev->dev, "clk_prepare_enable fail\n");
		return ret;
	}

	ret = nvt_hw_timer_proc_init();
	if (ret) {
		dev_err(&pdev->dev, "nvt_timer_proc_init fail\n");
		return ret;
	}

	dev_info(&pdev->dev, "nvt timer init success\n");

	return 0;
}

static int nvt_timer_remove(struct platform_device *pdev)
{
	nvt_timer_proc_exit();
	clk_disable_unprepare(nvt_timer->clk);
	return 0;
}

static struct of_device_id xxx_match_table[] = {
	{.compatible = "nvt,nvt_hwtimer"},
	{}
};

static struct platform_driver nvt_timer_driver = {
	.driver = {
		.name   = "nvt_timer_na51090",
		.owner = THIS_MODULE,
		.of_match_table = xxx_match_table,
	},
	.probe      = nvt_timer_probe,
	.remove     = nvt_timer_remove,
};


int __init nvt_timer_init(void)
{
	return platform_driver_register(&nvt_timer_driver);
}

void __exit nvt_timer_exit(void)
{
	platform_driver_unregister(&nvt_timer_driver);
}

arch_initcall(nvt_timer_init);
module_exit(nvt_timer_exit);

MODULE_AUTHOR("Novatek Corp.");
MODULE_DESCRIPTION("nvt timer driver");
MODULE_VERSION("1.00.001");
MODULE_LICENSE("GPL");
