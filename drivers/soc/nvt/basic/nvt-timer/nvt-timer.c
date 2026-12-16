/**
    NVT timer function
    NVT timer driver
    @file       nvt-timer.c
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
#include <linux/soc/nvt/nvt-timer.h>
#include <plat/hrtimer-reg.h>

DEFINE_SEMAPHORE(sema_timer);
struct list_head timer_list_root;

static struct nvt_timer_t *nvt_get_timer_info(unsigned int index)
{
	struct nvt_timer_t *curr_info, *next_info;

	down(&sema_timer);
	list_for_each_entry_safe(curr_info, next_info, &timer_list_root, list) {
		if (curr_info->index == index) {
			up(&sema_timer);
			return curr_info;
		}
	}
	up(&sema_timer);
	
	return NULL;
}

int nvt_timer_get_count(unsigned int num, u64 *count)
{
	struct nvt_timer_t *nvt_timer = nvt_get_timer_info(num);

	if (nvt_timer == NULL) {
		pr_err("%s: Timer index(%d) not find !!!\n", __func__, num);
		return -EINVAL;
	}

	if (nvt_timer->in_use == false) {
		dev_err(nvt_timer->dev, "Timer(%d) is not in use !!!\n", num);
		return -EINVAL;
	}

	*count = readl(nvt_timer->va + TMR_CNT_L);
	*count += (u64)readl(nvt_timer->va + TMR_CNT_H) << 32;

	return 0;
}
EXPORT_SYMBOL(nvt_timer_get_count);

int nvt_timer_reload(unsigned int num, u64 count)
{
	unsigned int val;
	unsigned long flags;
	struct nvt_timer_t *nvt_timer = nvt_get_timer_info(num);

	if (nvt_timer == NULL) {
		pr_err("%s: Timer index(%d) not find !!!\n", __func__, num);
		return -EINVAL;
	}

	if (nvt_timer->in_use == false) {
		dev_err(nvt_timer->dev, "Timer(%d) is not in use !!!\n", num);
		return -EINVAL;
	}

	spin_lock_irqsave(&nvt_timer->lock, flags);

	/* Timer Stop */
	val = readl(nvt_timer->va + TMR_CTRL);
	val &= GENMASK(31, TMR_EN);
	writel(val, (nvt_timer->va + TMR_CTRL));

	/* Set Target Time */
	val = (count) & GENMASK(31, 0);
	writel(val, (nvt_timer->va + TMR_TVAL_L));
	val = (count >> 32) & GENMASK(31, 0);
	writel(val, (nvt_timer->va + TMR_TVAL_H));

	/* Timer Start */
	val = readl(nvt_timer->va + TMR_CTRL);
	val |= ENABLE;
	writel(val, (nvt_timer->va + TMR_CTRL));

	spin_unlock_irqrestore(&nvt_timer->lock, flags);

	return 0;
}
EXPORT_SYMBOL(nvt_timer_reload);

int nvt_timer_stop(unsigned int num)
{
	unsigned int val;
	unsigned long flags;
	struct nvt_timer_t *nvt_timer = nvt_get_timer_info(num);

	if (nvt_timer == NULL) {
		pr_err("%s: Timer index(%d) not find !!!\n", __func__, num);
		return -EINVAL;
	}

	if (nvt_timer->in_use == false) {
		dev_err(nvt_timer->dev, "Timer(%d) is not in use !!!\n", num);
		return -EINVAL;
	}

	spin_lock_irqsave(&nvt_timer->lock, flags);

	val = readl(nvt_timer->va + TMR_CTRL);
	val &= GENMASK(31, TMR_EN);
	writel(val, (nvt_timer->va + TMR_CTRL));

	spin_unlock_irqrestore(&nvt_timer->lock, flags);

	return 0;
}
EXPORT_SYMBOL(nvt_timer_stop);

int nvt_timer_start(unsigned int num)
{
	unsigned int val;
	unsigned long flags;
	struct nvt_timer_t *nvt_timer = nvt_get_timer_info(num);

	if (nvt_timer == NULL) {
		pr_err("%s: Timer index(%d) not find !!!\n", __func__, num);
		return -EINVAL;
	}

	if (nvt_timer->in_use == false) {
		dev_err(nvt_timer->dev, "Timer(%d) is not in use !!!\n", num);
		return -EINVAL;
	}

	spin_lock_irqsave(&nvt_timer->lock, flags);

	val = readl(nvt_timer->va + TMR_CTRL);
	val |= ENABLE;
	writel(val, (nvt_timer->va + TMR_CTRL));

	spin_unlock_irqrestore(&nvt_timer->lock, flags);

	return 0;
}
EXPORT_SYMBOL(nvt_timer_start);

int nvt_timer_shutdown(unsigned int num)
{
	unsigned int val;
	unsigned long flags;
	struct nvt_timer_t *nvt_timer = nvt_get_timer_info(num);

	if (nvt_timer == NULL) {
		pr_err("%s: Timer index(%d) not find !!!\n", __func__, num);
		return -EINVAL;
	}

	if (nvt_timer->in_use == false) {
		dev_err(nvt_timer->dev, "Timer(%d) is not in use !!!\n", num);
		return -EINVAL;
	}

	spin_lock_irqsave(&nvt_timer->lock, flags);

	/* Clear Count */
	writel(0, (nvt_timer->va + TMR_TVAL_L));
	writel(0, (nvt_timer->va + TMR_TVAL_H));

	/* Disable Interrupt */
	writel(DISABLE, (nvt_timer->va + TMR_INTE_CPU));

	/* Clear Frequency */
	writel(TMR_MAX_HZ, (nvt_timer->va + TMR_CLK_DIV));

	/* Stop Timer */
	val = readl(nvt_timer->va + TMR_CTRL);
	val &= GENMASK(31, TMR_EN);
	writel(val, (nvt_timer->va + TMR_CTRL));

	spin_unlock_irqrestore(&nvt_timer->lock, flags);

	return 0;
}
EXPORT_SYMBOL(nvt_timer_shutdown);

int nvt_timer_setup(unsigned int num, bool freerun, u64 count, nvt_timer_callback_t callback)
{
	unsigned int val;
	unsigned long flags;
	struct nvt_timer_t *nvt_timer = nvt_get_timer_info(num);

	if (nvt_timer == NULL) {
		pr_err("%s: Timer index(%d) not find !!!\n", __func__, num);
		return -EINVAL;
	}

	spin_lock_irqsave(&nvt_timer->lock, flags);

	nvt_timer->in_use = true;

	nvt_timer->callback = callback;

	/* Set Count */
	val = (count) & GENMASK(31, 0);
	writel(val, (nvt_timer->va + TMR_TVAL_L));
	val = (count >> 32) & GENMASK(31, 0);
	writel(val, (nvt_timer->va + TMR_TVAL_H));

	/* Set Re-Load */
	writel(DISABLE, (nvt_timer->va + TMR_RLD));

	/* Set Interrupt */
	writel(ENABLE, (nvt_timer->va + TMR_INTE_CPU));

	/* Set Frequency */
	writel(TMR_MAX_HZ, (nvt_timer->va + TMR_CLK_DIV));

	/* Start Timer */
	val = readl(nvt_timer->va + TMR_CTRL);
	val |= ENABLE;
	if (freerun)
		val |= TMR_FREE_RUN;
	else
		val &= TMR_ONE_SHOT;
	writel(val, (nvt_timer->va + TMR_CTRL));

	spin_unlock_irqrestore(&nvt_timer->lock, flags);

	return 0;
}
EXPORT_SYMBOL(nvt_timer_setup);

void nvt_timer_dump(void)
{
	int i = 0;
	u64 count;
	struct nvt_timer_t *nvt_timer = NULL;

	do {
		nvt_timer = nvt_get_timer_info(i);

		if (nvt_timer != NULL) {
			if (nvt_timer_get_count(i, &count) != 0) {
				count = 0;
			}
			dev_info(nvt_timer->dev, "Timer(%d) is %s, count = %lld\n", nvt_timer->index, nvt_timer->in_use ? "in use" : "not use", count);
			i++;
		}

	} while (nvt_timer);
}

static irqreturn_t nvt_interrupt(int irq, void *dev_id)
{
	unsigned long flags;
	struct nvt_timer_t *nvt_timer = (struct nvt_timer_t *)dev_id;

	spin_lock_irqsave(&nvt_timer->lock, flags);

	writel(CLEAN, (nvt_timer->va + TMR_STS_CPU));

	spin_unlock_irqrestore(&nvt_timer->lock, flags);

	if (nvt_timer->callback != NULL) {
		nvt_timer->callback();
	}

	return IRQ_HANDLED;

}


static int nvt_timer_probe(struct platform_device *pdev)
{
	int ret = 0;
	struct resource *res;
	int irq;
	struct nvt_timer_t *nvt_timer = NULL;

	nvt_timer = devm_kzalloc(&pdev->dev, sizeof(struct nvt_timer_t), GFP_KERNEL);
	if (nvt_timer == NULL) {
		dev_err(&pdev->dev, "memory alloc fail !!!\n");
		return -ENOMEM;
	}
	nvt_timer->dev = &pdev->dev;

	if (device_property_read_u32(&pdev->dev, "index", &nvt_timer->index) < 0) {
		dev_err(&pdev->dev, "index not find on device tree !!!\n");
		return -EINVAL;
	}

	platform_set_drvdata(pdev, nvt_timer);

	list_add_tail(&nvt_timer->list, &timer_list_root);

	res = platform_get_resource(pdev, IORESOURCE_MEM, 0);
	if (res == NULL) {
		dev_err(&pdev->dev, "no memory resource defined\n");
		return -ENODEV;
	}

	nvt_timer->va = devm_ioremap_resource(&pdev->dev, res);
	if (IS_ERR(nvt_timer->va)) {
		dev_err(&pdev->dev, "ioremap fail !!!\n");
		return PTR_ERR(nvt_timer->va);
	}

	irq = platform_get_irq(pdev, 0);
	if (irq < 0) {
		dev_err(&pdev->dev, "no irq resource: %d\n", irq);
		return irq;
	}

	ret = request_irq(irq, nvt_interrupt, 0, pdev->name, nvt_timer);
	if (ret) {
		dev_err(&pdev->dev, "request_irq fail\n");
		return ret;
	}

	nvt_timer->clk = devm_clk_get(&pdev->dev, NULL);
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

	spin_lock_init(&nvt_timer->lock);

	dev_info(&pdev->dev, "nvt timer init success\n");

	return 0;
}

static int nvt_timer_remove(struct platform_device *pdev)
{
	struct nvt_timer_t *nvt_timer = platform_get_drvdata(pdev);

	nvt_timer_proc_exit();
	clk_disable_unprepare(nvt_timer->clk);
	kfree(nvt_timer);
	return 0;
}

static struct of_device_id xxx_match_table[] = {
	{.compatible = "nvt,nvt_hwtimer"},
	{}
};

static struct platform_driver nvt_timer_driver = {
	.driver = {
		.name   = "nvt_hwtimer",
		.owner = THIS_MODULE,
		.of_match_table = xxx_match_table,
	},
	.probe      = nvt_timer_probe,
	.remove     = nvt_timer_remove,
};


int __init nvt_timer_init(void)
{
	int ret;

	INIT_LIST_HEAD(&timer_list_root);

	ret = nvt_timer_proc_init();
	if (ret) {
		pr_err("nvt_timer_proc_init fail\n");
		return ret;
	}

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
MODULE_VERSION("1.00.000");
MODULE_LICENSE("GPL");
