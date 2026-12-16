/*
 * Klins Chen <klins_chen@novatek.com.tw>
 *
 */

#include <plat/nvt-sramctl.h>
#include <linux/clk.h>
#include <linux/spinlock.h>
#include <linux/interrupt.h>
#include <linux/of_address.h>
#include <plat/efuse_protected.h>
#include <scsi/scsi_host.h>
#include <linux/proc_fs.h>
#include "../core/hub.h"
#include <linux/kthread.h>
#include <linux/sched.h>
#include <linux/sysfs.h>
#include <uapi/linux/sched/types.h>
#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/writeback.h>
#include <linux/gpio.h>
#include <plat/top.h>

#define loc_cpu(lock, flags) spin_lock_irqsave(lock, flags)
#define unl_cpu(lock, flags) spin_unlock_irqrestore(lock, flags)

extern int ehci_mask_connect;

#define USB_SIMULATE_POWEROFF 0
DEFINE_SPINLOCK(task_remove);


#define U2PHY_SETREG(ofs,value)	writel((value), (volatile void __iomem *)(0xFD601000+((ofs)<<2)))
#define U2PHY_GETREG(ofs)	readl((volatile void __iomem *)(0xFD601000+((ofs)<<2)))

#ifdef CONFIG_DMA_COHERENT
#define USBH_ENABLE_INIT  (USBH_ENABLE_CE \
			| USB_MCFG_PFEN | USB_MCFG_RDCOMB \
			| USB_MCFG_SSDEN | USB_MCFG_UCAM \
			| USB_MCFG_EBMEN | USB_MCFG_EMEMEN)
#else
#define USBH_ENABLE_INIT  (USBH_ENABLE_CE \
			| USB_MCFG_PFEN | USB_MCFG_RDCOMB \
			| USB_MCFG_SSDEN \
			| USB_MCFG_EBMEN | USB_MCFG_EMEMEN)
#endif

#define ERR_CASE_MSK_1 0xFF
#define ERR_CASE_MSK_2 0xF
#define ERR_CASE_MSK_3 0x7
#define ERR_CASE_MSK_4 0x2
#define ERR_CASE_CHK_PARAM1 0xE0  //0x35: b[7..0] = {DMPULLDOWN, DPPULLDOWN, SUSPENDM, TERMSELECT, XCVRSELECT[1], XCVRSELECT[0], OPMODE[1], OPMODE[0]} = {1, 1, 1, 0, 0, 0, 0, 0}
#define ERR_CASE_CHK_PARAM2 0x2  //dbg_sel(1): b[3..0] = {rxvalid,rxvalidh,rxactive,rxerror} = {0, 0, 1, 0};
#define ERR_CASE_CHK_PARAM3 0x0 //dbg_sel(4): b[2..0] = {txready, txvalid, txvalidh} = {0, 0, 0}
#define ERR_CASE_CHK_PARAM4 0x0 //dbg_sel(6): b[1] = {hostdisconect} = {0}


static int monitor_daemon_port_rxa(void *data)
{
	//struct sched_param param = { .sched_priority = 99 };
	struct ehci_hcd *ehci = data;
	unsigned long usbbase = (unsigned long)ehci->caps;
	unsigned long tmpval, val1, val2, val3, val4, tmpvalusb;
	unsigned rxactive_abormal = 0;
	unsigned j_abormal = 0;

	printk("monitor_daemon_port_rxa start\n");

	//sched_setscheduler(current, SCHED_FIFO, &param);
	sched_set_fifo(current);
	current->flags |= PF_NOFREEZE;

	set_current_state(TASK_INTERRUPTIBLE);

	while (!kthread_should_stop()) {
		//1. get rx_active status
		tmpval = U2PHY_GETREG(0x37);
		tmpval &= ~(0xF); //b[3..0] = 0
		U2PHY_SETREG(0x37,tmpval);

		tmpval = U2PHY_GETREG(0x38);//readl((void __iomem *)(phy_reg + 0xE0));

		tmpvalusb = readl((void __iomem *)(usbbase + 0x80));
		tmpvalusb = (tmpvalusb >> 22);

		if ((ehci->remove_thread == 0) && (tmpval & 0x2) && (tmpvalusb == 0x2)) { //rx active case
			//utmi status
			val1 = U2PHY_GETREG(0x35);//readl((void __iomem *)(phy_reg + 0xD4));

			//dbg_sel = 1
			val2 = U2PHY_GETREG(0x37);//readl((void __iomem *)(phy_reg + 0xDC));
			val2 &= ~(0xF);
			val2 |= 1;
			U2PHY_SETREG(0x37,val2);//writel(val2, (void __iomem *)(phy_reg + 0xDC));
			val2 = U2PHY_GETREG(0x38);//readl((void __iomem *)(phy_reg + 0xE0));

			//dbg_sel = 4
			val3 = U2PHY_GETREG(0x37);//readl((void __iomem *)(phy_reg + 0xDC));
			val3 &= ~(0xF);
			val3 |= 4;
			U2PHY_SETREG(0x37,val3);//writel(val3, (void __iomem *)(phy_reg + 0xDC));
			val3 = U2PHY_GETREG(0x38);//readl((void __iomem *)(phy_reg + 0xE0));

			//dbg_sel = 6
			val4 = U2PHY_GETREG(0x37);//readl((void __iomem *)(phy_reg + 0xDC));
			val4 &= ~(0xF);
			val4 |= 6;
			U2PHY_SETREG(0x37,val4);//writel(val4, (void __iomem *)(phy_reg + 0xDC));
			val4 = U2PHY_GETREG(0x38);//readl((void __iomem *)(phy_reg + 0xE0));

			//printk("[p1] val1 val2 val3 val4 = (0x%x, 0x%x, 0x%x 0x%x)\n", val1, val2, val3, val4);
			if (((val1 & ERR_CASE_MSK_1) == ERR_CASE_CHK_PARAM1)
				 && ((val2 & ERR_CASE_MSK_2) == ERR_CASE_CHK_PARAM2)
				 && ((val3 & ERR_CASE_MSK_3) == ERR_CASE_CHK_PARAM3)
				 && ((val4 & ERR_CASE_MSK_4) == ERR_CASE_CHK_PARAM4)) {
				 rxactive_abormal++;
			} else {
				rxactive_abormal = 0;
			}

			if(rxactive_abormal > 10) { //do u2 phy reset
				rxactive_abormal = 0;
				printk("[p1] u2 phy reset for abnornal case!!\n");
				printk("[p1] val1 val2 val3 val4 = (0x%lx, 0x%lx, 0x%lx 0x%lx)\n", val1, val2, val3, val4);
				if (nvt_get_chip_id() == CHIP_NA51084) {
					tmpval = readl((void __iomem *)(usbbase + 0x400));
					tmpval |= (0x1 << 17);
					writel(tmpval, (void __iomem *)(usbbase + 0x400));

					tmpval = readl((void __iomem *)(usbbase + 0x400));
					tmpval &= ~(0x1 << 17);
					writel(tmpval, (void __iomem *)(usbbase + 0x400));
				} else {
					tmpval = readl((void __iomem *)(usbbase + 0x1c4));
					tmpval |= (0x1 << 13);
					writel(tmpval, (void __iomem *)(usbbase + 0x1c4));

					tmpval = readl((void __iomem *)(usbbase + 0x1c4));
					tmpval &= ~(0x1 << 13);
					writel(tmpval, (void __iomem *)(usbbase + 0x1c4));
				}
			}

			if ((ehci->remove_thread == 0) && (tmpvalusb == 0x2)) {
				tmpvalusb = readl((void __iomem *)(usbbase + 0x30));

				if(tmpvalusb == 0x805) {
					j_abormal++;
				} else {
					j_abormal = 0;
				}

				if(j_abormal > 20) {
					printk("abormal j state, reset controller!\n");
					j_abormal = 0;
					writel(0x10007, (void __iomem *)(usbbase + 0x10));
					writel(0x10005, (void __iomem *)(usbbase + 0x10));
					writel(0x3022000D, (void __iomem *)(usbbase + 0x40));
					writel(0x37, (void __iomem *)(usbbase + 0x18));
				}
			}
		}
		schedule_timeout_interruptible(msecs_to_jiffies(150));
	}

	set_current_state(TASK_RUNNING);
	return 0;
}


static int monitor_daemon_se(void *data)
{

	//struct sched_param param = { .sched_priority = 99 };
	struct ehci_hcd *ehci = data;
	//unsigned long usbbase = (unsigned long)ehci->caps;
	static int err_cnt = 0;


	//sched_setscheduler(current, SCHED_FIFO, &param);
	sched_set_fifo(current);
	current->flags |= PF_NOFREEZE;

	set_current_state(TASK_INTERRUPTIBLE);

	printk("monitor_daemon_se thread start\n");
	while(!kthread_should_stop()) {
		struct usb_device *udev;
		struct usb_hub *hub;
		int ret = 0;

		schedule_timeout_interruptible(msecs_to_jiffies(5000));
		if (test_bit(1, &ehci_to_hcd(ehci)->se1_mon)) {
			udev = usb_hub_find_child(ehci_to_hcd(ehci)->self.root_hub, 1);

			if (!udev) {
				printk("udev not ready\n");
			} else {
				hub = nvt_get_hub(udev);

				/* sent dummy cx */
				ret = get_dummy_cx_status(hub, udev);
				if (ret) {
					err_cnt++;

					if (err_cnt >= 3) {
						err_cnt = 0;
						set_bit(1, &ehci_to_hcd(ehci)->se1_err_flag);
						printk("found SE1 issue!!!\n");
						nvt_set_port_reset(hub, udev, 1);
					}
				}
			}
		} else {
			//printk("enumeration not ok\n");
		}
	}
	return 0;
}

/*
#ifdef CONFIG_PM
static void nvtim_plat_resume(struct usb_hcd *hcd)
{
	struct ehci_hcd *ehci = hcd_to_ehci(hcd);
	int retval, retry = 0;

	ehci_writel(ehci, ehci->periodic_dma, &ehci->regs->frame_list);
	ehci_writel(ehci, (u32)ehci->async->qh_dma, &ehci->regs->async_next);
	retry = 0;

	do {
		ehci_writel(ehci, INTR_MASK,
			&ehci->regs->intr_enable);

		retval = ehci_handshake(ehci, &ehci->regs->intr_enable,
				INTR_MASK, INTR_MASK, 250);
		retry++;
	} while (retval != 0);

	if (unlikely(retval != 0))
		ehci_err(ehci, "write fail!\n");
}
#endif
*/

static void nvtim_init_usbhc(struct platform_device *dev)
{
	struct usb_hcd	*hcd = platform_get_drvdata(dev);
	struct ehci_hcd *ehci = hcd_to_ehci(hcd);
	//struct clk	*puclk;
	u32		usbbase;
	u32		tmpval = 0;

	usbbase = (u32)ehci->caps;

#if IS_ENABLED(CONFIG_NVT_IVOT_PLAT_NA51055)
	printk("nvtim_init_usbhc\n");
#else
#if 1
	printk("nvtim_init_usbhc\n");
	{
		struct clk *source_clk;

		printk("nvtim_init_usbhc assert reset\n");
		source_clk = clk_get(&dev->dev, "f0600000.usb20");
		if (IS_ERR(source_clk)) {
			printk("faile to get clock f0600000.usb20\n");
		} else {
			/* toggle reset */
			clk_prepare(source_clk);
			clk_put(source_clk);
		}
		printk("R0x40=0x%08X\r\n",readl((volatile unsigned long *)(usbbase+0x40)));
	}
#endif
#endif
	//printk("IC-VER=0x%08X\r\n",readl((volatile unsigned long *)(0xFD0100F0)));

	if (nvt_get_chip_id() == CHIP_NA51084) {
		/* Set USB ID & VBUSI */
		writel((u32)0x00108D22, (volatile unsigned long *)(usbbase+0x400));
		udelay(64);

		/* Clear DEVPHY_SUSPEND[5] */
		tmpval = readl((volatile unsigned long *)(usbbase+0x1C8));
		tmpval &= ~(0x1<<31);
		writel(tmpval, (volatile unsigned long *)(usbbase+0x1C8));

		/* Clear HOSTPHY_SUSPEND[6] */
		tmpval = readl((volatile unsigned long *)(usbbase+0x40));
		tmpval &= ~(0x1<<6);
		writel(tmpval, (volatile unsigned long *)(usbbase+0x40));
		udelay(64);

		/* Clear FORCE_FS[9] and handle HALF_SPEED[1] */
		tmpval = readl((volatile unsigned long *)(usbbase+0x100));
		tmpval &= ~(0x1<<9);
		#ifdef CONFIG_FPGA_EMULATION
		tmpval |=  (0x1<<1);
		#endif
		writel(tmpval, (volatile unsigned long *)(usbbase+0x100));

		/* USB_ACCESS_SELECT[2] to 0 (DRAM only) */
		tmpval = readl((volatile unsigned long *)(usbbase+0x1C4));
		tmpval &= ~(0x1<<2);
		writel(tmpval, (volatile unsigned long *)(usbbase+0x1C4));

		/* Host EOF_BEHAVE[31] = 0 */
		tmpval = readl((volatile unsigned long *)(usbbase+0x80));
		tmpval &= ~(0x1<<31);
		writel(tmpval, (volatile unsigned long *)(usbbase+0x80));

		/* Clear EOF1=3[3:2] EOF2[5:4]=0 */
		tmpval = readl((volatile unsigned long *)(usbbase+0x40));
		tmpval &= ~(0x3<<4);
		tmpval |=  (0x3<<2);
		tmpval &= ~(0x3F<<8);
		tmpval |=  (0x22<<8);
		writel(tmpval, (volatile unsigned long *)(usbbase+0x40));

		/* Set FS EOF1=2[12:14]*/
		tmpval = readl((volatile unsigned long *)(usbbase+0x44));
		tmpval &= ~(0x7<<12);
		tmpval |= (0x2<<12);
		writel(tmpval, (volatile unsigned long *)(usbbase+0x44));

		#if USB_SIMULATE_POWEROFF
		printk("R0x40=0x%08X\r\n",readl((volatile unsigned long *)(usbbase+0x40)));
		#endif

		/* A_BUS_DROP[5] = 0 */
		tmpval = readl((volatile unsigned long *)(usbbase+0x80));
		tmpval &= ~(0x1<<5);
		writel(tmpval, (volatile unsigned long *)(usbbase+0x80));

		udelay(2);

		/* A_BUS_REQ[4] = 1 */
		tmpval = readl((volatile unsigned long *)(usbbase+0x80));
		tmpval |= (0x1<<4);
		writel(tmpval, (volatile unsigned long *)(usbbase+0x80));


	}else {

		/* Set USB ID & VBUSI */
		writel((u32)0x1, (volatile unsigned long *)(usbbase+0x310));
		udelay(64);

		/* Clear DEVPHY_SUSPEND[5] */
		tmpval = readl((volatile unsigned long *)(usbbase+0x1C8));
		tmpval &= ~(0x1<<5);
		writel(tmpval, (volatile unsigned long *)(usbbase+0x1C8));

		/* Clear HOSTPHY_SUSPEND[6] */
		tmpval = readl((volatile unsigned long *)(usbbase+0x40));
		tmpval &= ~(0x1<<6);
		writel(tmpval, (volatile unsigned long *)(usbbase+0x40));
		udelay(64);

		/* Clear FORCE_FS[9] and handle HALF_SPEED[1] */
		tmpval = readl((volatile unsigned long *)(usbbase+0x100));
		tmpval &= ~(0x1<<9);
		#ifdef CONFIG_FPGA_EMULATION
		tmpval |=  (0x1<<1);
		#endif
		writel(tmpval, (volatile unsigned long *)(usbbase+0x100));

		/* USB_ACCESS_SELECT[2] to 0 (DRAM only) */
		tmpval = readl((volatile unsigned long *)(usbbase+0x1C4));
		tmpval &= ~(0x1<<2);
		writel(tmpval, (volatile unsigned long *)(usbbase+0x1C4));

		/* Host EOF_BEHAVE[31] = 0 */
		tmpval = readl((volatile unsigned long *)(usbbase+0x80));
		tmpval &= ~(0x1<<31);
		writel(tmpval, (volatile unsigned long *)(usbbase+0x80));

		/* Clear EOF1=3[3:2] EOF2[5:4]=0 */
		tmpval = readl((volatile unsigned long *)(usbbase+0x40));
		tmpval &= ~(0x3<<4);
		tmpval |=  (0x3<<2);
		tmpval &= ~(0x3F<<8);
		tmpval |=  (0x22<<8);
		writel(tmpval, (volatile unsigned long *)(usbbase+0x40));

#if USB_SIMULATE_POWEROFF
		printk("R0x40=0x%08X\r\n",readl((volatile unsigned long *)(usbbase+0x40)));
#endif

		/* A_BUS_DROP[5] = 0 */
		tmpval = readl((volatile unsigned long *)(usbbase+0x80));
		tmpval &= ~(0x1<<5);
		writel(tmpval, (volatile unsigned long *)(usbbase+0x80));

		udelay(2);

		/* A_BUS_REQ[4] = 1 */
		tmpval = readl((volatile unsigned long *)(usbbase+0x80));
		tmpval |= (0x1<<4);
		writel(tmpval, (volatile unsigned long *)(usbbase+0x80));

	}


	/* Configure PHY related settings below */
	{
		UINT16 data=0;
		INT32 result=0;
		UINT32 temp;
		UINT8 u2_trim_swctrl=6, u2_trim_sqsel=4, u2_trim_resint=8;

		if(readl((volatile unsigned long *)(0xFD0100F0)) != 0x48210000) {
			u2_trim_swctrl = 4;
		}

		result= efuse_readParamOps(EFUSE_USBC_TRIM_DATA, &data);
		if(result == 0) {
			u2_trim_swctrl = data&0x7;
			u2_trim_sqsel  = (data>>3)&0x7;
			u2_trim_resint = (data>>6)&0x1F;
		}

		U2PHY_SETREG(0x51, 0x20);
		U2PHY_SETREG(0x50, 0x30);

		temp = U2PHY_GETREG(0x06);
		temp &= ~(0x7<<1);
		temp |= (u2_trim_swctrl<<1);
		U2PHY_SETREG(0x06, temp);

		temp = U2PHY_GETREG(0x05);
		temp &= ~(0x7<<2);
		temp |= (u2_trim_sqsel<<2);
		U2PHY_SETREG(0x05, temp);

		U2PHY_SETREG(0x52, 0x60+u2_trim_resint);
		U2PHY_SETREG(0x51, 0x00);

		writel(0x100+u2_trim_resint, (volatile unsigned long *)(usbbase+0x30C));
	}

}

static void nvtim_stop_usbhc(struct platform_device *dev)
{
	struct usb_hcd	*hcd = platform_get_drvdata(dev);
	struct ehci_hcd *ehci = hcd_to_ehci(hcd);
	u32		usbbase;
	u32		tmpval = 0;

	usbbase = (u32)ehci->caps;

	/* Host Reset */
	writel((readl((volatile unsigned long *)(usbbase+0x10)) | 0x2), (volatile unsigned long *)(usbbase+0x10));

	/* A_BUS_REQ[4] = 0 */
	tmpval = readl((volatile unsigned long *)(usbbase+0x80));
	tmpval &= ~(0x1<<4);
	writel(tmpval, (volatile unsigned long *)(usbbase+0x80));

	/* A_BUS_DROP[5] = 1 */
	tmpval = readl((volatile unsigned long *)(usbbase+0x80));
	tmpval |= (0x1<<5);
	writel(tmpval, (volatile unsigned long *)(usbbase+0x80));

	/* Toggle reset of D-PHY and Controller to avoid unexpected situations */
	{
		struct clk *source_clk;

		/* Toggle D-PHY */
		dev_info(&dev->dev, "%s: skip to get clock u2phy and go to toggle phyrstbase\n", __func__);
		if (nvt_get_chip_id() == CHIP_NA51084) {
			tmpval = readl((volatile unsigned long *)(usbbase + 0x400));
			tmpval |= (0x1 << 17);
			writel(tmpval, (volatile unsigned long *)(usbbase + 0x400));

			tmpval &= ~(0x1 << 17);
			writel(tmpval, (volatile unsigned long *)(usbbase + 0x400));
		} else {
			tmpval = readl((volatile unsigned long *)(usbbase + 0x1c4));
			tmpval |= (0x1 << 13);
			writel(tmpval, (volatile unsigned long *)(usbbase + 0x1c4));

			tmpval &= ~(0x1 << 13);
			writel(tmpval, (volatile unsigned long *)(usbbase + 0x1c4));
		}

		/* Toggle Controller */
		source_clk = clk_get(&dev->dev, "f0600000.usb20");
		if (IS_ERR(source_clk)) {
			dev_err(&dev->dev, "%s: can't find clock f0600000.usb20\n", __func__);
			source_clk = NULL;
		} else {
			/* toggle reset */
			clk_disable_unprepare(source_clk);
			clk_prepare_enable(source_clk);

			/* toggle reset during the next initialization */
			clk_disable_unprepare(source_clk);

			clk_put(source_clk);
		}
	}

	if (ehci->power_gpio[0] > 0)
		gpio_direction_output(ehci->power_gpio[0], !ehci->power_gpio[1]);
}

static void nvtim_fuse_log(struct ehci_hcd *ehci)
{
	u32 fusedata=0;
	u32	usbbase;

	usbbase = (u32)ehci->caps;

	fusedata += ((readl((volatile unsigned long *)(usbbase+(0x1000+(0x6<<2)))) & 0xFF) << 8);
	fusedata += ((readl((volatile unsigned long *)(usbbase+(0x1000+(0x5<<2)))) & 0xFF) << 16);
	ehci->fuseData = fusedata;
	//printk("ehci->fuseData = 0x%08X\n",ehci->fuseData);
}

/* configure so an HC device and id are always provided */
/* always called with process context; sleeping is OK */

/**
 * nvtim_usb_ehci_probe - initialize nt96660-based HCDs
 * Context: !in_interrupt()
 *
 * Allocates basic resources for this USB host controller, and
 * then invokes the start() method for the HCD associated with it
 * through the hotplug entry's driver_data.
 *
 */
static int nvtim_usb_ehci_probe(const struct hc_driver *driver,
			struct usb_hcd **hcd_out, struct platform_device *dev)
{
	struct device_node *dn = dev->dev.of_node;
	struct usb_hcd *hcd;
	struct ehci_hcd *ehci;
	struct resource res_mem;
	int retval;
	int irq;
	u32 se_patch_thread, mdm_comp = 0x0;
	struct task_struct *s_mon;
	u32 get_power_gpio[2];
	int  power_gpio[2], gain_mdm_comp, get_se_patch_thread;

#ifdef CONFIG_USE_OF
	irq = platform_get_irq(dev, 0);
	if (irq < 0) {
		pr_debug("resource[1] is not IORESOURCE_IRQ");
		return -ENXIO;
	}
#else
	if (dev->resource[1].flags != IORESOURCE_IRQ) {
		pr_debug("resource[1] is not IORESOURCE_IRQ");
		retval = -ENOMEM;
		return retval;
	}
	irq = dev->resource[1].start;
#endif
	if (of_property_read_u32_array(dev->dev.of_node, "power_gpio", get_power_gpio, 2)) {
		power_gpio[0] = -1;
		power_gpio[1] = -1;
	} else {
		power_gpio[0] = get_power_gpio[0];
		power_gpio[1] = get_power_gpio[1];

		gpio_direction_output(power_gpio[0], !power_gpio[1]);
		mdelay(200);
	}

	if (!of_property_read_u32(dev->dev.of_node, "patch_se1", &se_patch_thread)) {
		printk("open patch_se1!");
		get_se_patch_thread = se_patch_thread;
	} else {
		get_se_patch_thread = -1;
	}

	if (of_property_read_u32(dev->dev.of_node, "modem_comp", &mdm_comp)) {
		gain_mdm_comp = -1;
	} else {
		printk("mdm patch\n");
		gain_mdm_comp = mdm_comp;
	}

	retval = of_address_to_resource(dn, 0, &res_mem);
	if (retval) {
		dev_err(&dev->dev, "no address resource provided for index 0");
		return retval;
	}

	hcd = usb_create_hcd(driver, &dev->dev, driver->description);
	if (!hcd)
		return -ENOMEM;

	hcd->product_desc = driver->product_desc;
	if(readl((volatile unsigned long *)(0xFD0100F0)) != 0x48210000) {
		res_mem.start = res_mem.start + 0x0F000000;
		res_mem.end = res_mem.end + 0x0F000000;
	}
	hcd->rsrc_start = res_mem.start;
	hcd->rsrc_len = resource_size(&res_mem);

	hcd->regs = devm_ioremap_resource(&dev->dev, &res_mem);
	if (!hcd->regs) {
		pr_debug("ioremap failed");
		retval = -ENOMEM;
		goto err_register;
	}

#if IS_ENABLED(CONFIG_NVT_IVOT_PLAT_NA51055)
	printk("init usb20 clk\n");
	{
		struct clk *source_clk;

		printk("usb20 assert reset\n");
		source_clk = clk_get(&dev->dev, "f0600000.usb20");
		if (IS_ERR(source_clk)) {
			dev_err(&dev->dev, "%s: can't find clock f0600000.usb20\n", __func__);
			source_clk = NULL;
		} else {
			/* toggle reset */
			clk_prepare_enable(source_clk);
			clk_put(source_clk);
		}
	}
#endif

	/* This part is used in debug usage for using real usb addr. */
	/* hcd->regs =(void __iomem*) hcd->rsrc_start;
	 * if (!hcd->regs) {
	 *	pr_debug("ioremap failed");
	 *	retval = -ENOMEM;
	 *	goto err_register;
	 * }
	 */

	ehci = hcd_to_ehci(hcd);
	ehci->caps = hcd->regs;
	ehci->regs = (void __iomem *)ehci->caps +
	HC_LENGTH(ehci, readl((volatile unsigned long *)(&ehci->caps->hc_capbase)));

	ehci->sbrn = HCD_USB2;

	spin_lock_init(&ehci->host_lock);

	/* cache this readonly data; minimize chip reads */
	ehci->hcs_params = ehci_readl(ehci, &ehci->caps->hcs_params);

	ehci->se_patch_thread = get_se_patch_thread;

	ehci->power_gpio[0] = power_gpio[0];

	ehci->power_gpio[1] = power_gpio[1];
	ehci->remove_thread = 0;

	nvtim_fuse_log(ehci);
	nvtim_init_usbhc(dev);

	if (get_se_patch_thread > 0) {
		s_mon = kthread_run(monitor_daemon_se, ehci, "se1_monitor");
		if (IS_ERR(s_mon)) {
			pr_err("create monitor_daemon_se1 failed!\n");
			ehci->task_se_daemon = NULL;
		} else {
			ehci->task_se_daemon = s_mon;
		}
	}

	if (!of_property_read_u32(dev->dev.of_node, "patch_rxa", &se_patch_thread)) {
		ehci->task_nvt_daemon_rxa = kthread_run(monitor_daemon_port_rxa, ehci, "usb_rxmonitor");

		if (IS_ERR(ehci->task_nvt_daemon_rxa)) {
			pr_err("create task_nvt_daemon_rxa failed!\n");
			ehci->task_nvt_daemon_rxa = NULL;
		}
	}

	if (power_gpio[0] > 0) {
		gpio_direction_output(power_gpio[0], power_gpio[1]);
		mdelay(200);
	}

	retval = usb_add_hcd(hcd, irq, IRQF_SHARED);
	if (retval == 0) {
		if (gain_mdm_comp > 0) {
			set_bit(1, &ehci_to_hcd(ehci)->gain_mdm_comp);
		}

		platform_set_drvdata(dev, hcd);
		return retval;
	}

	nvtim_stop_usbhc(dev);

err_register:
	release_mem_region(hcd->rsrc_start, hcd->rsrc_len);
	usb_put_hcd(hcd);

	return retval;
}

static void nvt_remove_thread(struct usb_hcd *hcd)
{
	struct ehci_hcd *ehci = hcd_to_ehci(hcd);
	struct task_struct *s_mon;
	struct task_struct *p_mon;

	s_mon = ehci->task_se_daemon;
	if (s_mon) {
		kthread_stop(s_mon);
		ehci->task_se_daemon = NULL;
	}

	p_mon = ehci->task_nvt_daemon_rxa;
	if (p_mon) {
		kthread_stop(p_mon);
		ehci->task_nvt_daemon_rxa = NULL;
	}
}

/* may be called without controller electrically present */
/* may be called with controller, bus, and devices active */
static void nvtim_usb_ehci_remove(struct usb_hcd *hcd,
				struct platform_device *dev)
{
	struct ehci_hcd *ehci = hcd_to_ehci(hcd);
	unsigned long flags = 0x0;
	spin_lock_irqsave(&task_remove, flags);
	ehci->remove_thread = 1;
	spin_unlock_irqrestore(&task_remove, flags);

	nvt_remove_thread(hcd);

	usb_remove_hcd(hcd);
	//release_mem_region(hcd->rsrc_start, hcd->rsrc_len);
	pr_debug("calling usb_put_hcd\n");
	usb_put_hcd(hcd);
	nvtim_stop_usbhc(dev);
}

static struct proc_dir_entry *nvt_ehci_proc_root   = NULL;
static struct proc_dir_entry *nvt_ehci_proc_mc   = NULL;

static int nvt_ehci_mc_show(struct seq_file *sfile, void *v)
{
	seq_printf(sfile, "ehci_mask_connect %d\n", ehci_mask_connect);
	return 0;
}

static int nvt_ehci_mc_open(struct inode *inode, struct file *file)
{
	return single_open(file, nvt_ehci_mc_show, PDE_DATA(inode));
}



static ssize_t nvt_ehci_mc_write(struct file *file, const char __user *buffer,
								 size_t count, loff_t *ppos)
{
	unsigned int value_in;
	char value_str[32] = {'\0'};

	if (copy_from_user(value_str, buffer, count)) {
		return -EFAULT;
	}

	value_str[count] = '\0';
	sscanf(value_str, "%x\n", &value_in);
	//printk("ehci_mask_connect %d\n", value_in);
	ehci_mask_connect = value_in;

	return count;
}

static struct proc_ops nvt_ehci_mc_ops = {
	.proc_open   = nvt_ehci_mc_open,
	.proc_write  = nvt_ehci_mc_write,
	.proc_read   = seq_read,
	.proc_lseek = seq_lseek,
	.proc_release = single_release,
};

int nvt_ehci_proc_init(void)
{
	const char name[16] = "nvt_ehci";
	struct proc_dir_entry *root;
	int ret = 0;
	static int init = 0;

	if (init) {
		return 0;
	}

	root = proc_mkdir(name, NULL);
	if (!root) {
		ret = -ENOMEM;
		goto end;
	}

	nvt_ehci_proc_root = root;

	nvt_ehci_proc_mc = proc_create("ehci_mask_connect", S_IRUGO | S_IXUGO, nvt_ehci_proc_root, &nvt_ehci_mc_ops);
	if (!nvt_ehci_proc_mc) {
		printk("create proc node 'nvt_sata_reset_trigger' failed!\n");
		ret = -EINVAL;
		goto err1;
	}

	init = 1;

	return ret;

err1:
	proc_remove(nvt_ehci_proc_root);

end:
	return ret;

}

void nvt_ehci_proc_exit(void)
{

	if (nvt_ehci_proc_root) {
		static int init = 0;

		if (init) {
			return;
		}

		proc_remove(nvt_ehci_proc_root);
		nvt_ehci_proc_root = NULL;
		init = 1;
	}
}

static int nvtim_ehci_init(struct usb_hcd *hcd)
{
	struct ehci_hcd *ehci = hcd_to_ehci(hcd);
	u32 temp;
	int retval;
	u32 hcc_params;
	struct ehci_qh_hw   *hw;

	spin_lock_init(&ehci->lock);

	ehci->need_io_watchdog = 1;

	hrtimer_init(&ehci->hrtimer, CLOCK_MONOTONIC, HRTIMER_MODE_ABS);
	ehci->hrtimer.function = ehci_hrtimer_func;
	ehci->next_hrtimer_event = EHCI_HRTIMER_NO_EVENT;

	ehci->uframe_periodic_max = 100;

	/*
	 * hw default: 1K periodic list heads, one per frame.
	 * periodic_size can shrink by USBCMD update if hcc_params allows.
	 */
	ehci->periodic_size = DEFAULT_I_TDPS;

	INIT_LIST_HEAD(&ehci->async_unlink);
	INIT_LIST_HEAD(&ehci->async_idle);
	INIT_LIST_HEAD(&ehci->intr_unlink);
	INIT_LIST_HEAD(&ehci->intr_unlink_wait);
	INIT_LIST_HEAD(&ehci->intr_qh_list);
	INIT_LIST_HEAD(&ehci->cached_itd_list);
	INIT_LIST_HEAD(&ehci->cached_sitd_list);
	INIT_LIST_HEAD(&ehci->tt_list);

	retval = ehci_mem_init(ehci, GFP_KERNEL);
	if (retval < 0)
		return retval;

	/* controllers may cache some of the periodic schedule ... */
	hcc_params = ehci_readl(ehci, &ehci->caps->hcc_params);
	if (HCC_ISOC_CACHE(hcc_params))	/* full frame cache */
		ehci->i_thresh = 8;
	else				/* N microframes cached */
		ehci->i_thresh = 2 + HCC_ISOC_THRES(hcc_params);

	/*
	 * dedicate a qh for the async ring head, since we couldn't unlink
	 * a 'real' qh without stopping the async schedule [4.8].  use it
	 * as the 'reclamation list head' too.
	 * its dummy is used in hw_alt_next of many tds, to prevent the qh
	 * from automatically advancing to the next td after short reads.
	 */
	ehci->async->qh_next.qh = NULL;
	hw = ehci->async->hw;
	hw->hw_next = QH_NEXT(ehci, ehci->async->qh_dma);
	hw->hw_info1 = cpu_to_hc32(ehci, QH_HEAD);
	hw->hw_token = cpu_to_hc32(ehci, QTD_STS_HALT);
	hw->hw_qtd_next = EHCI_LIST_END(ehci);
	ehci->async->qh_state = QH_STATE_LINKED;
	hw->hw_alt_next = QTD_NEXT(ehci, ehci->async->dummy->qtd_dma);

	/* clear interrupt enables, set irq latency */
	if (log2_irq_thresh < 0 || log2_irq_thresh > 6)
		log2_irq_thresh = 0;
	temp = 1 << (16 + log2_irq_thresh);
	ehci->has_ppcd = 0;

	if (HCC_CANPARK(hcc_params)) {
		/* HW default park == 3, on hardware that supports it (like
		 * NVidia and ALI silicon), maximizes throughput on the async
		 * schedule by avoiding QH fetches between transfers.
		 *
		 * With fast usb storage devices and NForce2, "park" seems to
		 * make problems:  throughput reduction (!), data errors...
		 */
		if (park) {
			park = min_t(unsigned, park, 3);
			temp |= CMD_PARK;
			temp |= park << 8;
		}
	}

	if (HCC_PGM_FRAMELISTLEN(hcc_params)) {
		/* periodic schedule size can be smaller than default */
		temp &= ~(3 << 2);
		temp |= (EHCI_TUNE_FLS << 2);
		switch (EHCI_TUNE_FLS) {
		case 0:
			ehci->periodic_size = 1024; break;
		case 1:
			ehci->periodic_size = 512; break;
		case 2:
			ehci->periodic_size = 256; break;
		default:
			BUG();
		}
	}

	ehci->command = temp;
	hcd->has_tt = 1;
	hcd->self.sg_tablesize = 0;
	return 0;
}


static void nvtim_patch_usbhc(struct usb_hcd *hcd)
{
	struct ehci_hcd *ehci = hcd_to_ehci(hcd);
	unsigned int	command = ehci_readl(ehci, &ehci->regs->command);
	int retval, retry = 0;
	u32 usbbase;
	u32 tmpval = 0;
	unsigned long flags = 0x0;

	pr_info("%s enter\n", __FUNCTION__);

	if ((readl(&ehci->regs->port_status[0])) & PORT_CSC) {
		set_bit(1, &hcd->porcd_conn_chg);
	}

	if (ehci->power_gpio[0] > 0)
		gpio_direction_output(ehci->power_gpio[0], !ehci->power_gpio[1]);

	loc_cpu(&ehci->host_lock, flags);
	usbbase = (u32)ehci->caps;

	if (nvt_get_chip_id() == CHIP_NA51084) {
		retval = readl((volatile unsigned long *)(usbbase + 0x400));
		retval |= (0x1 << 17);
		writel(retval, (volatile unsigned long *)(usbbase + 0x400));

		retval &= ~(0x1 << 17);
		writel(retval, (volatile unsigned long *)(usbbase + 0x400));
	} else {
		retval = readl((volatile unsigned long *)(usbbase + 0x1c4));
		retval |= (0x1 << 13);
		writel(retval, (volatile unsigned long *)(usbbase + 0x1c4));

		retval &= ~(0x1 << 13);
		writel(retval, (volatile unsigned long *)(usbbase + 0x1c4));
	}

	command |= CMD_RESET;
	ehci_writel(ehci, command, &ehci->regs->command);

	do {
		retval = ehci_handshake(ehci, &ehci->regs->command,
					CMD_RESET, 0, 250 * 1000);
		retry++;
	} while (retval && retry < 3);

	if (unlikely(retval != 0 && retry >= 3))
		ehci_err(ehci, "reset fail!\n");

	command = ehci->command;

	ehci_writel(ehci, (command & ~((unsigned int)(CMD_RUN|CMD_PSE|CMD_ASE)))
			, &ehci->regs->command);
	ehci_writel(ehci, ehci->periodic_dma, &ehci->regs->frame_list);
	ehci_writel(ehci, (u32)ehci->async->qh_dma, &ehci->regs->async_next);
	retry = 0;

	do {
		ehci_writel(ehci, INTR_MASK,
			&ehci->regs->intr_enable);
		retval = ehci_handshake(ehci, &ehci->regs->intr_enable,
					INTR_MASK, INTR_MASK, 250);
		retry++;
	} while (retval != 0);

	if (unlikely(retval != 0))
		ehci_err(ehci, "write fail!\n");

	ehci->command &= ~((unsigned int)(CMD_PSE|CMD_ASE));

	/* Clear EOF1=3[3:2] EOF2[5:4]=0 */
	tmpval = readl((volatile unsigned long *)(usbbase+0x40));
	tmpval &= ~(0x3<<4);
	tmpval |=  (0x3<<2);
	writel(tmpval, (volatile unsigned long *)(usbbase+0x40));

	set_bit(1, &hcd->porcd);
	unl_cpu(&ehci->host_lock, flags);

	if (ehci->power_gpio[0] > 0)
		gpio_direction_output(ehci->power_gpio[0], ehci->power_gpio[1]);
}

static const struct hc_driver nvtivot_ehci_hc_driver = {
	.description =	  hcd_name,
	.product_desc =	 "usbhc-nvtivot",
	.hcd_priv_size =	sizeof(struct ehci_hcd),

	/*
	 * generic hardware linkage
	 */
	.irq =		ehci_irq,
	.flags =	 HCD_MEMORY | HCD_USB2 | HCD_BH | HCD_DMA,

	/*
	 * basic lifecycle operations
	 */
	.reset =	nvtim_ehci_init,
	.start =	ehci_run,
	.stop =		ehci_stop,
	.shutdown =	ehci_shutdown,

	/*
	 * managing i/o requests and associated device resources
	 */
	.urb_enqueue =	  ehci_urb_enqueue,
	.urb_dequeue =	  ehci_urb_dequeue,
	.endpoint_disable = ehci_endpoint_disable,
	.endpoint_reset =   ehci_endpoint_reset,

	/*
	 * scheduling support
	 */
	.get_frame_number = ehci_get_frame,

	/*
	 * root hub support
	 */
	.hub_status_data =  ehci_hub_status_data,
	.hub_control =	  ehci_hub_control,
	.bus_suspend =	  ehci_bus_suspend,
	.bus_resume =	   ehci_bus_resume,
	.relinquish_port =  ehci_relinquish_port,
	.port_handed_over = ehci_port_handed_over,

	.clear_tt_buffer_complete = ehci_clear_tt_buffer_complete,
	.port_nc =		  nvtim_patch_usbhc,
};

static int nvtim_ehci_hcd_drv_probe(struct platform_device *pdev)
{
	struct usb_hcd *hcd = NULL;
	int ret;

	pr_debug("In nvtim_ehci_hcd_drv_probe\n");

	if (usb_disabled())
		return -ENODEV;

#if IS_ENABLED(CONFIG_NVT_IVOT_PLAT_NA51055)
	nvt_disable_sram_shutdown(USB_SD);
#endif
	nvt_ehci_proc_init();

	ret = nvtim_usb_ehci_probe(&nvtivot_ehci_hc_driver, &hcd, pdev);
	return ret;
}

static int nvtim_ehci_hcd_drv_remove(struct platform_device *pdev)
{
	struct usb_hcd *hcd = platform_get_drvdata(pdev);
	pr_debug("In nvtim_ehci_hcd_drv_remove\n");
	nvtim_usb_ehci_remove(hcd, pdev);
	platform_set_drvdata(pdev, NULL);

	nvt_ehci_proc_exit();

#if IS_ENABLED(CONFIG_NVT_IVOT_PLAT_NA51055)
	nvt_enable_sram_shutdown(USB_SD);
#endif
	return 0;
}

#ifdef CONFIG_PM
static void nvtim_fuse_restore(struct ehci_hcd *ehci)
{
	u32	usbbase;

	usbbase = (u32)ehci->caps;

	writel((ehci->fuseData >> 8)&0xFF,  (volatile unsigned long *)(usbbase+(0x1000+(0x6<<2))));
	writel((ehci->fuseData >> 16)&0xFF, (volatile unsigned long *)(usbbase+(0x1000+(0x5<<2))));
	//printk("ehci->fuseData = 0x%08X\n",ehci->fuseData);
}

static void nvtim_suspend_usbhc(struct platform_device *dev)
{
	struct usb_hcd	*hcd = platform_get_drvdata(dev);
	struct ehci_hcd *ehci = hcd_to_ehci(hcd);
	u32		usbbase;

	usbbase = (u32)ehci->caps;

	/* Host PHY Suspend */
	writel((readl((volatile unsigned long *)(usbbase+0x40)) | 0x40), (volatile unsigned long *)(usbbase+0x40));
	udelay(1000);

}

static int nvtim_ehci_suspend(struct device *dev)
{
	struct usb_hcd *hcd = dev_get_drvdata(dev);
	bool do_wakeup = device_may_wakeup(dev);
	struct platform_device *pdev = to_platform_device(dev);
	int rc;
	int irq;

#ifdef CONFIG_USE_OF
	irq = platform_get_irq(pdev, 0);
	if (irq < 0) {
		pr_debug("resource[1] is not IORESOURCE_IRQ");
		return -ENXIO;
	}
#else
	if (dev->resource[1].flags != IORESOURCE_IRQ) {
		pr_debug("resource[1] is not IORESOURCE_IRQ");
		retval = -ENOMEM;
		return retval;
	}
	irq = dev->resource[1].start;
#endif

	rc = ehci_suspend(hcd, do_wakeup);
	disable_irq(irq);

	//nvtim_stop_usbhc(pdev);
	nvtim_suspend_usbhc(pdev);

	return rc;
}


static int nvtim_ehci_resume(struct device *dev)
{
	struct usb_hcd *hcd = dev_get_drvdata(dev);
	struct platform_device *pdev = to_platform_device(dev);
	struct ehci_hcd *ehci = hcd_to_ehci(hcd);
	int irq;

#ifdef CONFIG_USE_OF
	irq = platform_get_irq(pdev, 0);
	if (irq < 0) {
		pr_debug("resource[1] is not IORESOURCE_IRQ");
		return -ENXIO;
	}
#else
	if (dev->resource[1].flags != IORESOURCE_IRQ) {
		pr_debug("resource[1] is not IORESOURCE_IRQ");
		retval = -ENOMEM;
		return retval;
	}
	irq = dev->resource[1].start;
#endif

	nvtim_init_usbhc(pdev);
	nvtim_fuse_restore(ehci);
	//nvtim_plat_resume(hcd);

	ehci_resume(hcd, false);
	enable_irq(irq);
	return 0;
}
#else
static int nvtim_ehci_suspend(struct device *dev)
{
	ehci_err(hcd_to_ehci(dev_get_drvdata(dev)),
		"+-%s[%d]:CONFIG_PM NOT DEFINED\r\n", __func__, __LINE__);
	return 0;
}
static int nvtim_ehci_resume(struct device *dev)
{
	ehci_err(hcd_to_ehci(dev_get_drvdata(dev)),
		"+-%s[%d]:CONFIG_PM NOT DEFINED\r\n", __func__, __LINE__);
	return 0;
}
#endif

static const struct dev_pm_ops nvtivot_ehci_pm_ops = {
	.suspend	= nvtim_ehci_suspend,
	.resume	 = nvtim_ehci_resume,
};

#ifdef CONFIG_OF
static const struct of_device_id nvtivot_ehci_match[] = {
	{ .compatible = "nvt,ehci-nvtivot" },
	{},
};

MODULE_DEVICE_TABLE(of, nvtivot_ehci_match);
#endif

MODULE_ALIAS("ehci-nvtivot");
static struct platform_driver ehci_hcd_na51000_driver = {
	.probe = nvtim_ehci_hcd_drv_probe,
	.remove = nvtim_ehci_hcd_drv_remove,
	.driver = {
		.name = "ehci-nvtivot",
		.pm = &nvtivot_ehci_pm_ops,
#ifdef CONFIG_OF
		.of_match_table = nvtivot_ehci_match,
#endif
	}
};

MODULE_VERSION("1.00.007");
