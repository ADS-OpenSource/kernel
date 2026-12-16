/*
 * dfu.c -- Device Firmware Upgrade gadget
 *
 * Copyright (C) 2011 Samsung Electronics
 * author: Andrzej Pietrasiewicz <andrzej.p@xxxxxxxxxxx>
 *
 * Based on gadget zero:
 * Copyright (C) 2003-2007 David Brownell
 *
 * Contains modified parts from OpenMoko u-boot: drivers/usb/usbdfu.c
 * (C) 2007 by OpenMoko, Inc.
 * Author: Harald Welte <laforge@xxxxxxxxxxxx>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

#include <linux/kernel.h>
#include <linux/usb/ch9.h>
#include <linux/module.h>
#include <linux/usb/composite.h>

/*-------------------------------------------------------------------------*/

#define DRIVER_DESC		"USB download gadget"
#define DRIVER_VERSION		"2023/09/11"

/*
 * Thanks to NetChip Technologies for donating this product ID.
 *
 * DO NOT REUSE THESE IDs with any other driver!!  Ever!!
 * Instead:  allocate your own, using normal USB-IF procedures.
 */
#define DFU_VENDOR_ID	0x07B4	/* NetChip */
#define DFU_PRODUCT_ID	0x0109	/* Linux-USB File-backed Storage Gadget */


/*-------------------------------------------------------------------------*/
USB_GADGET_COMPOSITE_OPTIONS();

static struct usb_device_descriptor dfu_device_desc = {
	.bLength =		sizeof dfu_device_desc,
	.bDescriptorType =	USB_DT_DEVICE,

	/* .bcdUSB = DYNAMIC */
	.bDeviceClass =		USB_CLASS_PER_INTERFACE,

	/* Vendor and product id can be overridden by module parameters.  */
	.idVendor =		cpu_to_le16(DFU_VENDOR_ID),
	.idProduct =		cpu_to_le16(DFU_PRODUCT_ID),
	.bNumConfigurations =	1,
};

static const struct usb_descriptor_header *otg_desc[2];

static struct usb_string strings_dev[] = {
	[USB_GADGET_MANUFACTURER_IDX].s = "NVTIVOT USB",
	[USB_GADGET_PRODUCT_IDX].s = DRIVER_DESC,
	[USB_GADGET_SERIAL_IDX].s = "",
	{  } /* end of list */
};

static struct usb_gadget_strings stringtab_dev = {
	.language       = 0x0409,       /* en-us */
	.strings        = strings_dev,
};

static struct usb_gadget_strings *dev_strings[] = {
	&stringtab_dev,
	NULL,
};

//static unsigned int num_entities = 8;
//module_param_named(nents, num_entities, uint, S_IRUGO);
//MODULE_PARM_DESC(nents, "number of entities");


static struct usb_function_instance *fi_dfu;
static struct usb_function *f_dfu;

/****************************** Configurations ******************************/

static int dfu_do_config(struct usb_configuration *c)
{
	int ret;

	if (gadget_is_otg(c->cdev->gadget)) {
		c->descriptors = otg_desc;
		c->bmAttributes |= USB_CONFIG_ATT_WAKEUP;
	}

	f_dfu = usb_get_function(fi_dfu);
	if (IS_ERR(f_dfu))
		return PTR_ERR(f_dfu);


	ret = usb_add_function(c, f_dfu);
	if (ret)
		goto put_func;

	return 0;

put_func:
	usb_put_function(f_dfu);
	return ret;
}

static struct usb_configuration dfu_config_driver = {
	.label			= "Linux DFU",
	.bConfigurationValue	= 1,
	.bmAttributes		= USB_CONFIG_ATT_SELFPOWER,
};


/****************************** Gadget Bind ******************************/

static int dfu_bind(struct usb_composite_dev *cdev)
{
	int status;

	fi_dfu = usb_get_function_instance("dfu");
	if (IS_ERR(fi_dfu))
		return PTR_ERR(fi_dfu);

	status = usb_string_ids_tab(cdev, strings_dev);
	if (status < 0)
		goto fail_string_ids;
	dfu_device_desc.iProduct = strings_dev[USB_GADGET_PRODUCT_IDX].id;

	if (gadget_is_otg(cdev->gadget) && !otg_desc[0]) {
		struct usb_descriptor_header *usb_desc;

		usb_desc = usb_otg_descriptor_alloc(cdev->gadget);
		if (!usb_desc)
			goto fail_string_ids;
		usb_otg_descriptor_init(cdev->gadget, usb_desc);
		otg_desc[0] = usb_desc;
		otg_desc[1] = NULL;
	}

    dfu_config_driver.iConfiguration = 2;

	status = usb_add_config(cdev, &dfu_config_driver, dfu_do_config);
	if (status < 0)
		goto fail_otg_desc;

	usb_composite_overwrite_options(cdev, &coverwrite);
	dev_info(&cdev->gadget->dev,
		 DRIVER_DESC ", version: " DRIVER_VERSION "\n");
	return 0;

fail_otg_desc:
	kfree(otg_desc[0]);
	otg_desc[0] = NULL;
fail_string_ids:
	usb_put_function_instance(fi_dfu);
	return status;
}

static int dfu_unbind(struct usb_composite_dev *cdev)
{
	if (!IS_ERR(f_dfu))
		usb_put_function(f_dfu);

	if (!IS_ERR(fi_dfu))
		usb_put_function_instance(fi_dfu);

	kfree(otg_desc[0]);
	otg_desc[0] = NULL;
	return 0;
}

/****************************** Some noise ******************************/

static struct usb_composite_driver dfu_driver = {
	.name		= "g_dfu",
	.dev		= &dfu_device_desc,
	.max_speed	= USB_SPEED_SUPER_PLUS,
	.needs_serial	= 0,
	.strings	= dev_strings,
	.bind		= dfu_bind,
	.unbind		= dfu_unbind,
};

MODULE_DESCRIPTION(DRIVER_DESC);
MODULE_AUTHOR("Michal Nazarewicz");
MODULE_LICENSE("GPL");

static int __init dfu_init(void)
{
	return usb_composite_probe(&dfu_driver);
}
module_init(dfu_init);

static void __exit dfu_cleanup(void)
{
	usb_composite_unregister(&dfu_driver);
}
module_exit(dfu_cleanup);