/*
 * drivers/net/phy/na51103.c
 *
 * Driver for Novatek PHYs
 *
 * Copyright (c) 2021 Novatek Microelectronics Corp. All rights reserved.
 *
 */
#include <linux/phy.h>
#include <linux/module.h>
//#include <linux/gpio.h>
//#include <nvt-gpio.h>
//#include <nvt-gpio.h>
#include <linux/delay.h>
#ifdef CONFIG_OF
#include <linux/of.h>
#endif

#include "na51103_reg.h"
#include <plat/top.h>
static int bplug = 0;
static int g_enable_e_loopback = 0;
static int g_enable_i_loopback = 0;

static enum phy_state na510xx_phy_state = PHY_DOWN;

static void __iomem *NVT_PHY_BASE = 0;

static ssize_t loopback_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	return sprintf(buf, "external loopback mode is %s\n"
			"internal loopback mode is %s\n",
			(g_enable_e_loopback) ? "enable" : "disable",
			(g_enable_i_loopback) ? "enable" : "disable");
}

static ssize_t loopback_store(struct device *dev,
		struct device_attribute *attr,
		const char *buf, size_t len)
{
	struct phy_device *phydev = to_phy_device(dev);
	int enable_lm = 0, loopback_mode = 0, ret, val;

	ret = sscanf(buf, "%d %d", &loopback_mode, &enable_lm);

	if ((ret != 2) || ((loopback_mode >> 1) != 0) || ((enable_lm >> 1) != 0)) {
		printk("invalid loopback_mode : %d (internal = 0, external = 1)"
			"or enable value : %d (disable = 0, enable = 1)\n",
			loopback_mode, enable_lm);
		return -EINVAL;
	}

	if (loopback_mode == 1) {
		// external loppback mode
		if (enable_lm == 1) {
			phy_sw_reset_enable();
			iowrite32(0x3c, (void *)(NVT_PHY_BASE + 0x804));
			iowrite32(0x80, (void *)(NVT_PHY_BASE + 0x874));
			usleep_range(10000, 20000);
			phy_sw_reset_disable();
			g_enable_e_loopback = 1;
		} else {
			phy_sw_reset_enable();
			iowrite32(0x00, (void *)(NVT_PHY_BASE + 0x804));
			usleep_range(10000, 20000);
			phy_sw_reset_disable();
			g_enable_e_loopback = 0;
		}
	} else {
		//internal loopback mode
		if (enable_lm == 1) {
			val = phy_read(phydev, MII_BMCR);
			if (val < 0)
				return -EIO;

			val |= BMCR_LOOPBACK;

			ret = phy_write(phydev, MII_BMCR, val);
			if (ret < 0)
				return -EIO;
			g_enable_i_loopback = 1;
		} else {
			val = phy_read(phydev, MII_BMCR);
			if (val < 0)
				return -EIO;

			val &= ~BMCR_LOOPBACK;

			ret = phy_write(phydev, MII_BMCR, val);
			if (ret < 0)
				return -EIO;
			g_enable_i_loopback = 0;
		}
	}
	return len;
}

static DEVICE_ATTR_RW(loopback);

static int nvt_phy_sysfs_init(struct device *dev)
{
	return sysfs_create_file(&dev->kobj, &dev_attr_loopback.attr);
}

static void nvt_phy_sysfs_remove(struct device *dev)
{
	sysfs_remove_file(&dev->kobj, &dev_attr_loopback.attr);
}

/**
 * phy_poll_reset - Safely wait until a PHY reset has properly completed
 * @phydev: The PHY device to poll
 *
 * Description: According to IEEE 802.3, Section 2, Subsection 22.2.4.1.1, as
 *   published in 2008, a PHY reset may take up to 0.5 seconds.  The MII BMCR
 *   register must be polled until the BMCR_RESET bit clears.
 *
 *   Furthermore, any attempts to write to PHY registers may have no effect
 *   or even generate MDIO bus errors until this is complete.
 *
 *   Some PHYs (such as the Marvell 88E1111) don't entirely conform to the
 *   standard and do not fully reset after the BMCR_RESET bit is set, and may
 *   even *REQUIRE* a soft-reset to properly restart autonegotiation.  In an
 *   effort to support such broken PHYs, this function is separate from the
 *   standard phy_init_hw() which will zero all the other bits in the BMCR
 *   and reapply all driver-specific and board-specific fixups.
 */
static int phy_poll_reset(struct phy_device *phydev)
{
	/* Poll until the reset bit clears (50ms per retry == 0.6 sec) */
	unsigned int retries = 12;
	int ret;

	printk("%s: enter\r\n", __func__);
	do {
		msleep(50);
		ret = phy_read(phydev, MII_BMCR);
		if (ret < 0)
			return ret;
	} while (ret & BMCR_RESET && --retries);
	if (ret & BMCR_RESET)
		return -ETIMEDOUT;

	/* Some chips (smsc911x) may still need up to another 1ms after the
	 * BMCR_RESET bit is cleared before they are usable.
	 */
	usleep_range(1000, 2000);
	return 0;
}

/**
 * genphy_soft_reset - software reset the PHY via BMCR_RESET bit
 * @phydev: target phy_device struct
 *
 * Description: Perform a software PHY reset using the standard
 * BMCR_RESET bit and poll for the reset bit to be cleared.
 *
 * Returns: 0 on success, < 0 on failure
 */
static int nvt_soft_reset(struct phy_device *phydev)
{
	int val;
	int ret;

	printk("%s: enter\r\n", __func__);
	val = phy_read(phydev, MII_BMCR);
	if (val < 0)
		return val;

	val |= BMCR_RESET;

	ret = phy_write(phydev, MII_BMCR, val);
	if (ret < 0)
		return ret;

	return phy_poll_reset(phydev);
}

static int nvt_config_aneg(struct phy_device *phydev)
{
	int ret;

	printk("%s: enter\r\n", __func__);
	if (phydev->autoneg) {
		iowrite32(0xE0, (void *)(NVT_PHY_BASE + 0xB80));
	} else {
		iowrite32(0xA0, (void *)(NVT_PHY_BASE + 0xB80));
	}
	ret = genphy_config_aneg(phydev);
	if (ret) return ret;

	if (phydev->autoneg) {
		ret = genphy_restart_aneg(phydev);
	}

	return ret;
}

static void eth_phy_poweron(void)
{
	unsigned long reg;

	printk("%s: enter\r\n", __func__);
	if (NVT_PHY_BASE == NULL) {
		printk("%s: NVT_PHY_BASE is NULL\r\n", __func__);
		return;
	}

	reg = ioread32((void *)(NVT_PHY_BASE + 0x8F8));
	iowrite32(reg | (1 << 7), (void *)(NVT_PHY_BASE + 0x8F8));
	usleep_range(20, 40);
	reg = ioread32((void *)(NVT_PHY_BASE + 0x8C8));
	iowrite32(reg & (~(1 << 0)), (void *)(NVT_PHY_BASE + 0x8C8));
	usleep_range(200, 400);
	reg = ioread32((void *)(NVT_PHY_BASE + 0x8C8));
	iowrite32(reg & (~(1 << 1)), (void *)(NVT_PHY_BASE + 0x8C8));
	usleep_range(250, 500);
	reg = ioread32((void *)(NVT_PHY_BASE + 0xAE8));
	iowrite32(reg & (~(1 << 0)), (void *)(NVT_PHY_BASE + 0xAE8));
	reg = ioread32((void *)(NVT_PHY_BASE + 0x8CC));
	iowrite32(reg & (~(1 << 0)), (void *)(NVT_PHY_BASE + 0x8CC));
	reg = ioread32((void *)(NVT_PHY_BASE + 0x8DC));
	iowrite32(reg | (1 << 0), (void *)(NVT_PHY_BASE + 0x8DC));
	reg = ioread32((void *)(NVT_PHY_BASE + 0x89C));
	iowrite32(reg & (~(1 << 0)), (void *)(NVT_PHY_BASE + 0x89C));
}

static int nvt_resume(struct phy_device *phydev)
{
	//int ret = 0;
	int inv_led = 0;
#ifdef CONFIG_OF
	struct device_node *of_node = of_find_node_by_path("/phy@f0443800");
	struct device_node *of_node_64 = of_find_node_by_path("/phy@2,f0443800");
#endif

	printk("%s: enter\r\n", __func__);
//	mutex_lock(&phydev->lock);
#ifdef CONFIG_OF
	if (of_node || of_node_64) {
		printk("%s: find node\r\n", __func__);
		if (!of_property_read_u32(of_node, "led-inv", &inv_led)) {
			printk("%s: led-inv %d found\r\n", __func__, inv_led);
		} else if (!of_property_read_u32(of_node_64, "led-inv", &inv_led)) {
			printk("%s: led-inv %d found\r\n", __func__, inv_led);
		}
	}
#endif

	na510xx_phy_state = phydev->state;

	if (NVT_PHY_BASE != NULL) {
		eth_phy_poweron();
		set_am_option();
		set_best_setting();
		phy_sw_reset_enable();
		set_break_link_timer();
		set_two_leds_link_act();
		if (inv_led) {
			set_led_inv();
		}
		usleep_range(10000, 20000);
		phy_sw_reset_disable();
	} else {
		printk("%s: NVT_PHY_BASE is NULL\r\n", __func__);
	}
	usleep_range(50, 100);
	genphy_config_aneg(phydev);

//	mutex_unlock(&phydev->lock);

	return 0;
}

static int nvt_suspend(struct phy_device *phydev)
{
	printk("%s: enter\r\n", __func__);

	mutex_lock(&phydev->lock);
	bplug = 0;
	mutex_unlock(&phydev->lock);

	return 0;
//	return genphy_suspend(phydev);
}

static void nvt_link_change_notify(struct phy_device *phydev)
{
	int status, phy_link;
	status = phy_read(phydev, MII_BMSR);
	if (status < 0) {
		printk("%s phy_read fail : 0x%x\r\n", __func__, status);
		return;
	}

	if ((status & BMSR_LSTATUS) == 0)
		phy_link = 0;
	else
		phy_link = 1;

	if (((na510xx_phy_state != PHY_HALTED) && (phydev->state == PHY_HALTED)) ||
		((phydev->state == PHY_CHANGELINK) && (!phy_link))) {
		printk("%s remove\r\n", __func__);
		bplug = 0;
		if (NVT_PHY_BASE != NULL) {
			eq_reset_enable();
			msleep(50);
			eq_reset_disable();
		}
	} else if ((bplug == 0) && (phydev->state == PHY_RUNNING)) {
		printk("%s plug\r\n", __func__);
		phy_write(phydev, 0x1F, 0xC00);
		bplug = 1;
	}
	na510xx_phy_state = phydev->state;
}

static int nvt_probe(struct phy_device *phydev)
{
	PIN_GROUP_CONFIG pinmux_config[1];
	struct device *dev = &phydev->mdio.dev;
	int ret = 1;
#ifdef CONFIG_OF
	struct device_node *np;
	const __be32 *cell;
#endif
	phys_addr_t eth0_pa = 0, eth1_pa = 0;

	printk("%s: enter\r\n", __func__);

	if (NVT_PHY_BASE != NULL) {
		printk("Warning: emb phy already on, please check pinmux setting\r\n");
		return 0;
	}

#ifdef CONFIG_OF
	np = of_find_compatible_node(NULL, NULL, "nvt,synopsys_eth");
	if (np) {
		cell = of_get_property(np, "reg", NULL);
		if (cell) {
			eth0_pa = of_read_number(cell, of_n_addr_cells(np));
//			printk("%s: reg = 0x%llx\r\n", __func__, eth0_pa);
		} else {
			printk("%s: Get eth0 reg fail", __func__);
			return -1;
		}
	} else {
		printk("%s: Not get dts node", __func__);
		return -1;
	}

	np = of_find_compatible_node(np, NULL, "nvt,synopsys_eth");
	if (np) {
		cell = of_get_property(np, "reg", NULL);
		if (cell) {
			eth1_pa = of_read_number(cell, of_n_addr_cells(np));
//			printk("%s: reg = 0x%llx\r\n", __func__, eth1_pa);
		} else {
			printk("%s: Get eth1 reg fail", __func__);
			return -1;
		}
	} else {
		printk("%s: Not get dts node", __func__);
		return -1;
	}
#endif
	if (!eth0_pa || !eth1_pa) {
		printk("%s: Get base addr error", __func__);
		return -1;
	}

	pinmux_config[0].pin_function = PIN_FUNC_ETH;
	nvt_pinmux_capture(pinmux_config, 1);
	printk("%s: get pinmux 0x%x\r\n", __func__, pinmux_config[0].config);
	if (!((pinmux_config[0].config & PIN_ETH2_CFG_RMII_1ST_PINMUX) ||
	      (pinmux_config[0].config & PIN_ETH2_CFG_RGMII_1ST_PINMUX))) {
		printk("NVT EMB phy route to MAC1\r\n");
		NVT_PHY_BASE = ioremap_nocache(eth1_pa + ETH_TO_PHY_OFFSET, PHY_BASE_SIZE);
	} else {
		printk("NVT EMB phy route to MAC0\r\n");
		NVT_PHY_BASE = ioremap_nocache(eth0_pa + ETH_TO_PHY_OFFSET, PHY_BASE_SIZE);
	}
	if (!NVT_PHY_BASE) {
		printk("Fail to map memory\r\n");
		return -1;
	}

	ret = nvt_phy_sysfs_init(dev);
	if (ret) {
		printk("%s: sysfs init fail ret = %d\r\n", __func__, ret);
	}

	printk("Get remap addr 0x%px\r\n", NVT_PHY_BASE);

	return 0;
}

static void nvt_remove(struct phy_device *phydev)
{
	struct device *dev = &phydev->mdio.dev;
	printk("%s: enter\r\n", __func__);

	nvt_phy_sysfs_remove(dev);
	iounmap(NVT_PHY_BASE);
}

static struct phy_driver novatek_drv[] = {
	{
		.phy_id             = 0x00000001,
		.name               = "Novatek Fast Ethernet Phy",
		.phy_id_mask        = 0x001fffff,
		.features           = PHY_BASIC_FEATURES,
		.probe              = nvt_probe,
		.remove             = nvt_remove,
		.soft_reset         = nvt_soft_reset,
		.config_init        = genphy_config_init,
		.config_aneg        = nvt_config_aneg,
		.read_status        = genphy_read_status,
		.suspend            = nvt_suspend,
		.resume	            = nvt_resume,
		.link_change_notify	= nvt_link_change_notify,
	},
};

module_phy_driver(novatek_drv);

static struct mdio_device_id __maybe_unused novatek_tbl[] = {
	{ 0x00000001, 0x001fffff },
	{ }
};

MODULE_DEVICE_TABLE(mdio, novatek_tbl);

MODULE_DESCRIPTION("Novatek Ethernet PHY Driver");
MODULE_VERSION("1.00.009");
MODULE_LICENSE("GPL");
