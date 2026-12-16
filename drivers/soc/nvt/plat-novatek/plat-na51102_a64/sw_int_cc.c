/*
 * SW Interrupt driver on CC hw
 *
 * Copyright (c) 2022 - Novatek Microelectronics Corp.
 *
 * This file is licensed under the terms of the GNU General Public
 * License version 2. This program is licensed "as is" without any
 * warranty of any kind, whether express or implied.
 */

#include <linux/interrupt.h>
#include <linux/io.h>
#include <linux/irq.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/cdev.h>
#include <linux/fs.h>
#include <linux/platform_device.h>

#include <plat/hardware.h>

#define DRV_VERSION             "1.00.000"
#define MODULE_NAME		"nvt_sw_int"
#define MODULE_MINOR_COUNT	1

#define CPU2_ACT_REG		(0x20)
#define CPU2_STS_REG		(0x24)
#define CPU2_INTEN_REG		(0x28)

#define TRIG_CPU2_MSK		(1<<1)

struct sw_int_data {
	struct device           *dev;
	void __iomem            *base;
	int			irq;

	struct class		*p_class;
	struct device		*pdevice;	// from device_create()

	struct cdev		cdev;
	dev_t			dev_id;
};

static irqreturn_t drv_isr(int irq, void *devid)
{
	struct sw_int_data *pdata = (struct sw_int_data*)devid;
	u32	reg;

	reg = readl(pdata->base + CPU2_STS_REG);
//	printk("%s: reg 0x%x\r\n", __func__, reg);
	writel(TRIG_CPU2_MSK, pdata->base + CPU2_STS_REG);	// clear INT

	return IRQ_HANDLED;
}

static void drv_init(struct sw_int_data *pdata)
{
	writel(TRIG_CPU2_MSK, pdata->base + CPU2_INTEN_REG);
}

static int file_open(struct inode *inode, struct file *file)
{
	struct sw_int_data *pdata;

	pdata = container_of(inode->i_cdev, struct sw_int_data, cdev);
	file->private_data = pdata;

	return 0;
}

static ssize_t file_write(struct file *file, const char __user *data,
		       size_t len, loff_t *ppos)
{
	struct sw_int_data *pdata = (struct sw_int_data*)file->private_data;

	writel(TRIG_CPU2_MSK, pdata->base + CPU2_ACT_REG);

	return len;
}

struct file_operations cdev_fops = {
	.owner	= THIS_MODULE,
	.open    = file_open,
	.write	= file_write,
	.llseek	= no_llseek,
};

static int sw_int_probe(struct platform_device *pdev)
{
	struct sw_int_data *data;
	int ret = 0;

	printk("%s: driver probed\r\n", __func__);

	data = devm_kzalloc(&pdev->dev, sizeof(*data), GFP_KERNEL);
        if (!data) {
		printk("%s: alloc driver data fail\r\n", __func__);
		ret = -ENOMEM;
		goto err_out;
	}

	data->irq = platform_get_irq(pdev, 0);
	ret = request_irq(data->irq, drv_isr, IRQF_TRIGGER_HIGH, "CC_SW_INT", data);
	if (ret) {
		printk("%s: request irq fail\r\n", __func__);
		goto err_free_mem;
	}

	data->base = ioremap_nocache(NVT_CC_BASE_PHYS, 0x1000);
	if (!data->base) {
		printk("%s: base addr remap fail\r\n", __func__);
		ret = -ENODEV;
		goto err_free_irq;
	}

	data->dev = &pdev->dev;

	//Dynamic to allocate Device ID
	ret = alloc_chrdev_region(&data->dev_id, 0, MODULE_MINOR_COUNT, MODULE_NAME);
	if (ret) {
		printk("%s: alloc chrdev fail\r\n", __func__);
		goto err_unmap;
	}

	cdev_init(&data->cdev, &cdev_fops);
	data->cdev.owner = THIS_MODULE;

	ret = cdev_add(&data->cdev, data->dev_id, MODULE_MINOR_COUNT);
	if (ret) {
		printk("%s: cdev add fail\r\n", __func__);
		goto err_unreg_chrdev;
	}

	data->p_class = class_create(THIS_MODULE, MODULE_NAME);
	if (IS_ERR(data->p_class)) {
		printk("%s: class create fail\r\n", __func__);
		goto err_del_cdev;
	}

	data->pdevice = device_create(data->p_class, NULL,
				MKDEV(MAJOR(data->dev_id), MINOR(data->dev_id)),
				NULL, MODULE_NAME"%d", 0);
	if (IS_ERR(data->pdevice)) {
		printk("%s: device create fail\r\n", __func__);
		goto err_destroy_class;
	}

	drv_init(data);

	platform_set_drvdata(pdev, data);

	goto err_out;

err_destroy_class:
	class_destroy(data->p_class);
err_del_cdev:
	cdev_del(&data->cdev);
err_unreg_chrdev:
	unregister_chrdev_region(data->dev_id, MODULE_MINOR_COUNT);
err_unmap:
	iounmap(data->base);
err_free_irq:
	free_irq(data->irq, data);
err_free_mem:
	devm_kfree(&pdev->dev, data);
err_out:
	return ret;
}

static int sw_int_remove(struct platform_device *pdev)
{
	struct sw_int_data *data = platform_get_drvdata(pdev);

	device_destroy(data->p_class, MKDEV(MAJOR(data->dev_id), MINOR(data->dev_id)));
	class_destroy(data->p_class);
	cdev_del(&data->cdev);
	unregister_chrdev_region(data->dev_id, MODULE_MINOR_COUNT);
	iounmap(data->base);
	free_irq(data->irq, data);
	devm_kfree(&pdev->dev, data);

	return 0;
}

static const struct of_device_id sw_int_of_match[] = {
        { .compatible = "nvt,sw-int-cc", },
        {},
};
MODULE_DEVICE_TABLE(of, sw_int_of_match);

static struct platform_driver sw_int_driver = {
        .probe  = sw_int_probe,
        .remove = sw_int_remove,
        .driver = {
                .name = "nvt-sw-int-cc",
                .of_match_table = sw_int_of_match,
        },
};
module_platform_driver(sw_int_driver);

MODULE_VERSION(DRV_VERSION);
MODULE_LICENSE("GPL v2");

