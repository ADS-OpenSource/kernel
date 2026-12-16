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

#define VERBOSE_DEBUG
#define DEBUG

#include <linux/kernel.h>
#include <linux/utsname.h>
#include <linux/device.h>
#include <linux/fs.h>
#include <linux/kthread.h>
#include <linux/freezer.h>
#include <linux/delay.h>
#include <linux/mm.h>

#include <linux/completion.h>
#include <linux/dcache.h>
#include <linux/delay.h>
#include <linux/fcntl.h>
#include <linux/file.h>
#include <linux/sched/signal.h>
#include <linux/limits.h>
#include <linux/rwsem.h>
#include <linux/slab.h>
#include <linux/spinlock.h>
#include <linux/string.h>
#include <linux/module.h>
#include <linux/uaccess.h>

#include <linux/usb/ch9.h>
#include <linux/usb/gadget.h>
#include <linux/usb/composite.h>

#include <linux/nospec.h>

#include "configfs.h"
#include <linux/usb/dfu.h>


#define DBG(d, fmt, args...) \
	dev_dbg(&(d)->gadget->dev , fmt , ## args)
#define VDBG(d, fmt, args...) \
	dev_vdbg(&(d)->gadget->dev , fmt , ## args)
#define ERROR(d, fmt, args...) \
	dev_err(&(d)->gadget->dev , fmt , ## args)
#define INFO(d, fmt, args...) \
	dev_info(&(d)->gadget->dev , fmt , ## args)


#define DFU_DRIVER_DESC		"DFU Gadget"
#define DFU_DRIVER_VERSION		"2023/09/11"

/* Thanks to NetChip Technologies for donating this product ID.  */
#define DRIVER_VENDOR_NUM		0x07B4
#define DRIVER_PRODUCT_NUM		0x0109


#define STRING_MANUFACTURER		0
#define STRING_PRODUCT			1
#define STRING_SERIAL			2
#define STRING_DFU_NAME			0
#define DFU_STR_BASE			4


#define	DFU_CONFIG_VAL			1

#define USB_BUFSIZ			4096
#define FILE_BUF_LEN			512

#define RET_STALL			-1
#define RET_ZLP				0
#define RET_STAT_LEN			6

#define ALTSETTING_BASE			0
#define STRING_ALTSETTING_BASE		0

#define DFU_READ			0
#define DFU_WRITE			1

const char *function_name[] = {"loader", "fdt", "atf", "uboot", "linux",
								"rootfs", "rootfs1", "app"};

enum dfu_buffer_state {
	BUF_STATE_SENDING = -2,
	BUF_STATE_RECEIVING,
	BUF_STATE_EMPTY = 0,
	BUF_STATE_FULL
};

struct dfu_dev {
	spinlock_t			lock;
	struct usb_function	function;
	struct usb_gadget		*gadget;
	struct dfu_entity		*entities;
	struct dfu_entity_ctx		*contexts;
	struct device			sysfs_dfu;
	bool				sysfs_dfu_reg;
	struct kref			ref;
	struct usb_request		*req;	/* for control responses */

	/* USB configuration related */
	u8				config;
	u8				altsetting;
	enum dfu_state			dfu_state;
	unsigned int			dfu_status;
	struct usb_descriptor_header	**functions;
	struct usb_string		*strings;

	/* worker thread handling */
	struct task_struct		*thread;
	struct completion		thread_completion;
	unsigned long			atomic_flags;
#define REGISTERED			0
#define TERMINATED			1
	struct usb_request		*thr_rq; /* device->host transfer */
	atomic_t			dnload_count;
	//struct completion		dnload_completion;
	u16				dnload_len;
	atomic_t			upload_count;
	struct completion		upload_completion;
	u16				upload_len;
	wait_queue_head_t	io_wait;
	enum dfu_buffer_state		state;

	/* interface/config setting handling */
	atomic_t			cfg_chng_pending;
	u8				new_config;
	u8				new_altsetting;
	u16				old_w_length;
	bool				do_reset;

	/* autoresume timer */
	//struct timer_list		resume;
};

struct dfu_entity {
	char		*name;
	void		*ctx;
	int		(*prepare)(void *ctx, u8 mode);
	int		(*read_block)(void *ctx, unsigned int n, void *buf);
	int		(*write_block)(void *ctx, unsigned int n, void *buf);
	int		(*finish)(void *ctx, u8 mode);
};

struct dfu_function_opts {
	struct config_group group;
	struct dfu_entity_ctx *entity;
};

struct f_dfu_opts {
	struct usb_function_instance func_inst;
	struct dfu_function_opts funcs;
	struct config_group *default_groups[2];
};

//static struct usb_gadget_driver dfu_driver;
//static struct dfu_dev *the_dfu;

static unsigned int num_entities = 8;
//module_param_named(nents, num_entities, uint, S_IRUGO);
//MODULE_PARM_DESC(nents, "number of entities");

static char manufacturer[50];
static const char longname[] = "DFU Gadget";
/* default serial number takes at least two packets */
static const char serial[] = "0123456789.0123456789.012345678";
static const char dfu_name[] = "Device Firmware Upgrade";
static const char shortname[] = "dfu";

static char file_buf[FILE_BUF_LEN];

static struct usb_device_descriptor device_desc = {
	.bLength =		sizeof device_desc,
	.bDescriptorType =	USB_DT_DEVICE,
	.bcdUSB =		__constant_cpu_to_le16(0x0100),
	.bDeviceClass =		USB_CLASS_VENDOR_SPEC,
	.idVendor =		__constant_cpu_to_le16(DRIVER_VENDOR_NUM),
	.idProduct =		__constant_cpu_to_le16(DRIVER_PRODUCT_NUM),
	.iManufacturer =	STRING_MANUFACTURER,
	.iProduct =		STRING_PRODUCT,
	.iSerialNumber =	STRING_SERIAL,
	.bNumConfigurations =	1,
};

static struct usb_config_descriptor dfu_config = {
	.bLength =		sizeof dfu_config,
	.bDescriptorType =	USB_DT_CONFIG,
	/* compute wTotalLength on the fly */
	.bNumInterfaces =	1,
	.bConfigurationValue =	DFU_CONFIG_VAL,
	.iConfiguration =	STRING_DFU_NAME,
	.bmAttributes =		USB_CONFIG_ATT_ONE | USB_CONFIG_ATT_SELFPOWER,
	.bMaxPower =		1,	/* self-powered */
};

static struct dfu_function_descriptor dfu_func = {
	.bLength =		sizeof dfu_func,
	.bDescriptorType =	DFU_DT_FUNC,
	.bmAttributes =		DFU_BIT_WILL_DETACH |
				DFU_BIT_MANIFESTATION_TOLERANT |
				DFU_BIT_CAN_UPLOAD |
				DFU_BIT_CAN_DNLOAD,
	.wDetachTimeOut =	0,
	.wTransferSize =	USB_BUFSIZ,
	.bcdDFUVersion =	__constant_cpu_to_le16(0x0110),
};

static struct usb_interface_descriptor dfu_intf_runtime = {
	.bLength =		sizeof dfu_intf_runtime,
	.bDescriptorType =	USB_DT_INTERFACE,
	.bNumEndpoints =	0,
	.bInterfaceClass =	USB_CLASS_APP_SPEC,
	.bInterfaceSubClass =	1,
	.bInterfaceProtocol =	1,
	.iInterface =		STRING_DFU_NAME,
};

static struct usb_qualifier_descriptor dev_qualifier = {
	.bLength =		sizeof dev_qualifier,
	.bDescriptorType =	USB_DT_DEVICE_QUALIFIER,
	.bcdUSB =		__constant_cpu_to_le16(0x0200),
	.bDeviceClass =		USB_CLASS_VENDOR_SPEC,
	.bNumConfigurations =	1,
};

static struct usb_gadget_strings stringtab_runtime = {
	.language	= 0x0409,	/* en-us */
	//.strings	= strings_runtime,
};

static struct usb_gadget_strings *dfu_strings_array[] = {
	&stringtab_runtime,
	NULL,
};

/*
 * Prototypes to improve code readability
 */
static void dfu_reset_config(struct dfu_dev *dev);
static int dfu_set_config(struct dfu_dev *dev, unsigned number);
static void empty_complete(struct usb_ep *ep, struct usb_request *req);

/*
 *
 * DFU storage backend
 *
 */
typedef int (*rw_op)(struct file *fp, void *buf, unsigned int len,
			 unsigned long from);

struct dfu_entity_ctx {
	loff_t			length; /* size of the entity */
	loff_t			num_done; /* total bytes handled */
	u8			*buf; /* buffer for one chunk */
	unsigned int		buf_len; /* one chunk length */
	unsigned int		buffered; /* # available bytes in buf */
	unsigned int		num_read; /* bytes read into buf */
	int			full:1; /* file cannot grow anymore */
	int			prepared:1; /* good for operation */
	rw_op			read; /* chunk read op for this medium */
	rw_op			write; /* chunk write op for this medium */
	struct dfu_entity	*this_entity; /* the containing entity */
	struct device		dev; /* sysfs entry */
	int			registered:1; /* registration flag */
	int			sysfs_attr:1; /* attribute creation flag */
	struct file		*fp; /* associated file */
	int			ro:1; /* file not writeable */
	int			wo:1; /* file not readable */
	struct mutex		file_mutex; /* serialize r/w and file change */
};

void dfu_set_entity_param(unsigned int num)
{
	num_entities = num;
}
EXPORT_SYMBOL(dfu_set_entity_param);


static inline struct f_dfu_opts *
dfu_opts_from_func_inst(const struct usb_function_instance *fi)
{
	return container_of(fi, struct f_dfu_opts, func_inst);
}

static inline struct dfu_dev *dfu_from_func(struct usb_function *f)
{
	return container_of(f, struct dfu_dev, function);
}

static inline void reset_context(void *ctx)
{
	struct dfu_entity_ctx *ct = ctx;
	ct->buffered = 0;
	ct->num_done = 0;
	ct->num_read = 0;
	ct->full = false;
	ct->prepared = false;
}

static inline bool ctx_prepared(void *ctx)
{
	struct dfu_entity_ctx *ct = ctx;

	return ct->prepared;
}

static inline struct inode *ctx_inode(void *ctx)
{
	struct dfu_entity_ctx *ct = ctx;

	return ct->fp ?
		ct->fp->f_path.dentry ? ct->fp->f_path.dentry->d_inode : NULL
		: NULL;
}

static int prepare(void *ctx, u8 mode)
{
	struct dfu_entity_ctx *ct = ctx;

	reset_context(ct);

	ct->prepared = true;

	if (!ct->fp && ct->this_entity->name) {
		struct inode *inode = NULL;

		ct->fp = filp_open(ct->this_entity->name, O_RDWR | O_LARGEFILE| O_CREAT, 0);
		if (EROFS == PTR_ERR(ct->fp)) {
			printk(KERN_INFO "1entity %s is RO\n", ct->this_entity->name);
			ct->ro = 1;
			ct->fp = filp_open(ct->this_entity->name,
						 O_RDONLY | O_LARGEFILE, 0);
		}
		if (IS_ERR(ct->fp))
			goto file_err;

		if (!(ct->fp->f_mode & FMODE_WRITE)) {
			ct->ro = 1;
			printk(KERN_INFO "2entity %s is RO\n", ct->this_entity->name);
		}

		if (ct->fp->f_path.dentry)
			inode = ctx_inode(ct);
		if (inode && S_ISBLK(inode->i_mode)) {
			if (bdev_read_only(inode->i_bdev)) {
				printk(KERN_INFO "3entity %s is RO\n", ct->this_entity->name);
				ct->ro = 1;
			}
		} else if (!inode || !S_ISREG(inode->i_mode)) {
			printk(KERN_INFO "invalid file type: %s\n",
				   ct->this_entity->name);
			goto file_err;
		}
		if (!ct->fp->f_op) {
			printk(KERN_INFO "invalid file: %s\n",
				   ct->this_entity->name);
			goto file_err;
		}

		ct->length = i_size_read(inode->i_mapping->host);
	}

	printk(KERN_DEBUG "Prepared entity %s\n", ct->this_entity->name);
	return 0;

file_err:
	ct->fp = NULL;
	return -1;
}

static int finish(void *ctx, u8 mode)
{
	struct dfu_entity_ctx *ct = ctx;
	struct inode *changed_inode = NULL;

	if (mode == DFU_WRITE && ct->fp) {
		int ret = 0;

		if (ct->buffered > 0) {
			ct->write(ct->fp, ct->buf, ct->buffered,
				  ct->num_done);
		}

		inode_lock(ctx_inode(ct));
		if (!ret) {
			struct iattr newattrs;

			ct->length = ct->num_done + ct->buffered;

			newattrs.ia_size = ct->length;
			newattrs.ia_valid = ATTR_SIZE | ATTR_MTIME | ATTR_CTIME;
			if (ct->fp) {
				newattrs.ia_file = ct->fp;
				newattrs.ia_valid |= ATTR_FILE;
			}

			/* Remove suid/sgid on truncate too */
			ret = should_remove_suid(ct->fp->f_path.dentry);
			if (ret)
				newattrs.ia_valid |= ret | ATTR_FORCE;

			changed_inode = ctx_inode(ct);

			ret = notify_change(ct->fp->f_path.dentry, &newattrs, &changed_inode);

			inode_unlock(ctx_inode(ct));
		}
	}

	/*file sync!!*/
	if(ct->fp) {
		vfs_fsync(ct->fp, 0);
		filp_close(ct->fp, current->files);
	}
	ct->prepared = false;
	printk(KERN_INFO "Finished entity %s\n", ct->this_entity->name);

	return 0;
}

static int read_file(struct file *fp, void *buf, unsigned int len,
			 unsigned long from)
{
	loff_t offs = from;

	return kernel_read(fp, (char __user *)buf, len, &offs);
}

static int write_file(struct file *fp, void *buf, unsigned int len,
			  unsigned long from)
{
	loff_t offs = from;
    int ret = 0;

    ret = kernel_write(fp, (char __user *)buf, len, &offs);

    if (signal_pending(current))
		return -EINTR;

	return ret;
}
/*
 * Adapt transport layer buffer size to storage chunk size
 *
 * return < n to indicate no more data to read
 */
static int read_block(void *ctx, unsigned int n, void *buf)
{
	struct dfu_entity_ctx *ct = ctx;
	unsigned int nread = 0;

	if (n == 0 || !ct->fp || ct->wo)
		return 0;

	while (nread < n) {
		unsigned int copy;

		if (ct->num_done >= ct->length)
			break;
		if (ct->buffered == 0) {
			ct->num_read = (unsigned int) min((loff_t)ct->buf_len,
						ct->length - ct->num_done);
			ct->read(ct->fp, ct->buf, ct->num_read, ct->num_done);
			ct->buffered = ct->num_read;
		}
		copy = min(n - nread, ct->buffered);

		memcpy(buf + nread, ct->buf + ct->num_read - ct->buffered,
			   copy);
		nread += copy;
		ct->buffered -= copy;
		ct->num_done += copy;
	}
	return nread;
}

/*
 * Adapt transport layer buffer size to storage chunk size
 */
static int write_block(void *ctx, unsigned int n, void *buf)
{
	struct dfu_entity_ctx *ct = ctx;
	unsigned int nwritten = 0;

	if (n == 0 || !ct->fp || ct->ro)
		return 0;

	while (nwritten < n) {
		unsigned int copy;

		if (ct->full)
			break;
		if (ct->buffered >= ct->buf_len) {
            //printk("ct->buffered = %u\n", ct->buffered);
			int rc = ct->write(ct->fp, ct->buf, ct->buf_len,
					   ct->num_done);
			if (rc == 0) {
				ct->full = true;
				break;
			}
			ct->buffered = 0;
			ct->num_done += ct->buf_len;
		}
		copy = min(n - nwritten, ct->buf_len - ct->buffered); // 211-0=211, 512-211=301

		memcpy(ct->buf + ct->buffered, buf + nwritten, copy);
		nwritten += copy;
		ct->buffered += copy;
	}

	return nwritten;
}

static int build_entities(struct dfu_entity *ents,
			  struct dfu_entity_ctx *ctxs, unsigned int n)
{
	int i;
	for (i = 0; i < n; ++i) {
		char *s;

		s = kzalloc(15 * sizeof(char), GFP_KERNEL);
		if (!s)
			goto nomem;
		strcpy(s, function_name[i]);

		ctxs[i].buf = file_buf;
		ctxs[i].buf_len = FILE_BUF_LEN;
		ctxs[i].read = read_file;
		ctxs[i].write = write_file;
		ctxs[i].this_entity = &ents[i];

		ents[i].name = s;
		ents[i].ctx = &ctxs[i];
		ents[i].prepare = prepare;
		ents[i].finish = finish;
		ents[i].read_block = read_block;
		ents[i].write_block = write_block;
	}

	return 0;
nomem:
	while (--i)
		kfree(ents[i].name);
	return -ENOMEM;
}


ssize_t attr_show(struct device *dev, struct device_attribute *attr, char *buf)
{
	int alt = (long) dev_get_drvdata(dev);

	struct dfu_dev *dfu_dev = (struct dfu_dev *) dev_get_drvdata(dev->parent);
	sprintf(buf, "%s", dfu_dev->entities[alt].name);
	return strlen(buf) + 1;
}

ssize_t attr_store(struct device *dev, struct device_attribute *attr,
		   const char *buf, size_t count)
{
	int alt = (long) dev_get_drvdata(dev);
	struct dfu_dev *dfu_dev = (struct dfu_dev *) dev_get_drvdata(dev->parent);
	struct dfu_entity_ctx *ctx = &dfu_dev->contexts[alt];
	char *name;
	int rc;

	do
		rc = mutex_lock_interruptible(&ctx->file_mutex);
	while (rc);

	name = kzalloc((count + 1) * sizeof(char), GFP_KERNEL);
	if (name) {
		strcpy(name, buf);
		kfree(dfu_dev->entities[alt].name);
		dfu_dev->entities[alt].name = name;

		name = kzalloc((count + 1) * sizeof(char), GFP_KERNEL);
		if (name) {
			strcpy(name, buf);
			kfree(dfu_dev->strings[STRING_ALTSETTING_BASE + alt].s);
			dfu_dev->strings[STRING_ALTSETTING_BASE + alt].s = name;
		}
	}
	if (ctx->fp) {
		filp_close(ctx->fp, current->files);
		ctx->fp = NULL;
	}
	reset_context(ctx);
	mutex_unlock(&ctx->file_mutex);

	return count;
}

DEVICE_ATTR(fname, 0644, attr_show, attr_store);

static inline struct f_dfu_opts *to_f_dfu_opts(struct config_item *item)
{
	return container_of(to_config_group(item), struct f_dfu_opts,
				func_inst.group);
}


static ssize_t f_dfu_fname_store(struct config_item *item,
						const char *page, size_t len)
{
	return 0;
}

static ssize_t f_dfu_fname_show(struct config_item *item, char *page)
{
	return 0;
}

static inline struct dfu_function_opts *to_dfu_function_opts(struct config_item *item)
{
	return container_of(to_config_group(item), struct dfu_function_opts, group);
}

static void dfu_attr_release(struct config_item *item)
{
	struct f_dfu_opts *opts = to_f_dfu_opts(item);

	usb_put_function_instance(&opts->func_inst);
}

static struct configfs_item_operations dfu_item_ops = {
	.release	= dfu_attr_release,
};

CONFIGFS_ATTR(f_dfu_, fname);



static struct configfs_attribute *dfu_attrs[] = {
	&f_dfu_attr_fname,
	NULL,
};

static void dfu_entity_attr_release(struct config_item *item)
{
	struct dfu_function_opts *opt = to_dfu_function_opts(item);
	kfree(opt);
}

static struct configfs_item_operations dfu_entity_ops = {
	.release		= dfu_entity_attr_release,
};


static const struct config_item_type dfu_func_entity = {
	.ct_item_ops	= &dfu_entity_ops,
	.ct_attrs	= dfu_attrs,
	.ct_owner	= THIS_MODULE,
};

static struct config_group *dfu_fun_make(struct config_group *group,
					 const char *name)
{
	struct dfu_function_opts *opts;
	struct f_dfu_opts *dfu_opts;
	int ret;

	dfu_opts = to_f_dfu_opts(&group->cg_item);

	opts = kzalloc(sizeof(*opts), GFP_KERNEL);
	if (!opts) {
		ret = -ENOMEM;
		goto out;
	}

	config_group_init_type_name(&opts->group, name, &dfu_func_entity);

	return &opts->group;
out:
	return ERR_PTR(ret);
}

static struct configfs_group_operations dfu_group_ops = {
	.make_group	= dfu_fun_make,
	//.drop_item	= fsg_lun_drop,
};

static const struct config_item_type dfu_func_type = {
	.ct_item_ops	= &dfu_item_ops,
	.ct_group_ops	= &dfu_group_ops,
	//.ct_attrs	= dfu_attrs,
	.ct_owner	= THIS_MODULE,
};

static int sleep_thread(struct dfu_dev *dev)
{
	int	rc;

	rc = wait_event_interruptible(dev->io_wait,
				smp_load_acquire(&dev->state) >=
					BUF_STATE_EMPTY);
	return rc ? -EINTR : 0;
}

static int dfu_storage_thread(void *data)
{
	struct dfu_entity *de;
	struct dfu_entity_ctx *ctx;
	struct dfu_dev *dev = data;
	int n, rc;

	allow_signal(SIGINT);
	allow_signal(SIGTERM);
	allow_signal(SIGKILL);
	allow_signal(SIGUSR1);

	set_freezable();
	//set_current_state(TASK_INTERRUPTIBLE);
	while (true) {
		//try_to_freeze();

		/* no other threads do the below check */
		if (atomic_read(&dev->upload_count)) {
			atomic_dec(&dev->upload_count);
			de = &dev->entities[dev->altsetting];
			ctx = de->ctx;
			do
				rc = mutex_lock_interruptible(&ctx->file_mutex);
			while (rc);
			if (!ctx_prepared(de->ctx)) {
				printk(KERN_DEBUG "Upload from entity %s\n",
					   de->name);
				de->prepare(de->ctx, DFU_READ);
			}
			n = de->read_block(de->ctx, dev->upload_len,
					   dev->req->buf);

			/* no more data to read from this entity */
			if (n < dev->upload_len)
				de->finish(de->ctx, DFU_READ);
			dev->req->length = n;
			dev->req->zero = dev->req->length < dev->upload_len;
			usb_ep_queue(dev->gadget->ep0, dev->req, GFP_ATOMIC);
			wait_for_completion_interruptible(&dev->upload_completion);
			if (n >= 0 && n < dev->upload_len)
				dev->dfu_state = DFU_STATE_dfuIDLE;
			mutex_unlock(&ctx->file_mutex);
		}
		/* no other threads do the below check */
		if (atomic_read(&dev->cfg_chng_pending)) {
			atomic_dec(&dev->cfg_chng_pending);
			spin_lock(&dev->lock);
			if (dev->do_reset)
				dfu_reset_config(dev);
			dfu_set_config(dev, dev->new_config);
			dev->altsetting = dev->new_altsetting;
			spin_unlock(&dev->lock);
			dev->req->length = 0;
			dev->req->zero = 0 < dev->old_w_length;
			usb_ep_queue(dev->gadget->ep0, dev->req, GFP_ATOMIC);
		}
		/* no other threads do the below check */
		if (atomic_read(&dev->dnload_count)) {
			atomic_dec(&dev->dnload_count);
			dev->state = BUF_STATE_RECEIVING;
			dev->thr_rq->length = dev->dnload_len;
			dev->thr_rq->zero =
				dev->thr_rq->length < dev->dnload_len;
			usb_ep_queue(dev->gadget->ep0, dev->thr_rq, GFP_ATOMIC);

			set_current_state(TASK_RUNNING);

			sleep_thread(dev);
			//wait_for_completion_interruptible(&dev->dnload_completion);
			de = &dev->entities[dev->altsetting];
			ctx = de->ctx;

			do
				rc = mutex_lock_interruptible(&ctx->file_mutex);
			while (rc);

			if (!ctx_prepared(de->ctx)) {
				printk(KERN_INFO "Download to entity %s\n",
					   de->name);
				de->prepare(de->ctx, DFU_WRITE);
			}

			if (dev->thr_rq->length > 0) {
				n = de->write_block(de->ctx, dev->thr_rq->length,
						dev->thr_rq->buf);
			} else {
				de->finish(de->ctx, DFU_WRITE);
			}

			mutex_unlock(&ctx->file_mutex);
		}

		if (signal_pending(current)) {
			set_bit(TERMINATED, &dev->atomic_flags);
			break;
		}
		schedule();
		set_current_state(TASK_INTERRUPTIBLE);
	}

	set_current_state(TASK_RUNNING);
	complete_and_exit(&dev->thread_completion, 0);
}

/*
 *
 * DFU protocol
 *
 */
static void dnload_request_complete(struct usb_ep *ep, struct usb_request *req)
{
	struct dfu_dev *dev = req->context;

	//complete(&dev->dnload_completion);
	smp_store_release(&dev->state, BUF_STATE_FULL);
	wake_up(&dev->io_wait);
}

static void upload_request_complete(struct usb_ep *ep, struct usb_request *req)
{
	struct dfu_dev *dev = req->context;

	//complete(&dev->upload_completion);
	smp_store_release(&dev->state, BUF_STATE_FULL);
	wake_up(&dev->io_wait);
}

static void handle_getstatus(struct usb_request *req)
{
	struct dfu_status *dstat = (struct dfu_status *)req->buf;
	struct dfu_dev *dev = req->context;

	switch (dev->dfu_state) {
	case DFU_STATE_dfuDNLOAD_SYNC:
	case DFU_STATE_dfuDNBUSY:
		dev->dfu_state = DFU_STATE_dfuDNLOAD_IDLE;
		break;
	case DFU_STATE_dfuMANIFEST_SYNC:
		break;
	default:
		break;
	}

	/* send status response */
	dstat->bStatus = dev->dfu_status;
	dstat->bwPollTimeout[0] = 0xB8;
	dstat->bwPollTimeout[1] = 0x0B;
	dstat->bwPollTimeout[2] = 0x0;
	dstat->bState = dev->dfu_state;
	dstat->iString = 0;
}

static void handle_getstate(struct usb_request *req)
{
	struct dfu_dev *dev = req->context;

	((u8 *)req->buf)[0] = dev->dfu_state & 0xff;
	req->actual = sizeof(u8);
}

static int handle_upload(struct usb_request *req, u16 len)
{
	struct dfu_dev *dev = req->context;

	atomic_inc(&dev->upload_count);
	req->complete = upload_request_complete;
	dev->upload_len = len;

	wake_up_process(dev->thread);

	return -1;
}

static int handle_dnload(struct dfu_dev *dev, u16 len)
{
	struct usb_request *req = dev->thr_rq;


	if (len == 0)
		dev->dfu_state = DFU_STATE_dfuMANIFEST_SYNC;

	atomic_inc(&dev->dnload_count);

	req->complete = dnload_request_complete;
	dev->dnload_len = len;

	wake_up_process(dev->thread);

	return -1;
}

static int
dfu_handle(struct dfu_dev *dev, struct usb_gadget *gadget, const struct usb_ctrlrequest *ctrl)
{
	//struct dfu_dev *dev = get_gadget_data(gadget);
	struct usb_request *req = dev->req;
	u16 len = le16_to_cpu(ctrl->wLength);

	switch (dev->dfu_state) {
	case DFU_STATE_appIDLE:
		switch (ctrl->bRequest) {
		case USB_REQ_DFU_GETSTATUS:
			handle_getstatus(req);
			return RET_STAT_LEN;
		case USB_REQ_DFU_GETSTATE:
			handle_getstate(req);
			break;
		case USB_REQ_DFU_DETACH:
			dev->dfu_state = DFU_STATE_appDETACH;
			dev->dfu_state = DFU_STATE_dfuIDLE;
			return RET_ZLP;
		default:
			return RET_STALL;
		}
		break;
	case DFU_STATE_appDETACH:
		switch (ctrl->bRequest) {
		case USB_REQ_DFU_GETSTATUS:
			handle_getstatus(req);
			return RET_STAT_LEN;
		case USB_REQ_DFU_GETSTATE:
			handle_getstate(req);
			break;
		default:
			dev->dfu_state = DFU_STATE_appIDLE;
			return RET_STALL;
		}
		/* FIXME: implement timer to return to appIDLE */
		break;
	case DFU_STATE_dfuIDLE:
		switch (ctrl->bRequest) {
		case USB_REQ_DFU_DNLOAD:
			if (len == 0) {
				dev->dfu_state = DFU_STATE_dfuERROR;
				return RET_STALL;
			}
			dev->dfu_state = DFU_STATE_dfuDNLOAD_SYNC;
			return handle_dnload(dev, len);
		case USB_REQ_DFU_UPLOAD:
			dev->dfu_state = DFU_STATE_dfuUPLOAD_IDLE;
			return handle_upload(req, len);
		case USB_REQ_DFU_ABORT:
			/* no zlp? */
			return RET_ZLP;
		case USB_REQ_DFU_GETSTATUS:
			handle_getstatus(req);
			return RET_STAT_LEN;
		case USB_REQ_DFU_GETSTATE:
			handle_getstate(req);
			break;
		case USB_REQ_DFU_DETACH:
			/* Proprietary extension: 'detach' from idle mode and
			 * get back to runtime mode in case of USB Reset.  As
			 * much as I dislike this, we just can't use every USB
			 * bus reset to switch back to runtime mode, since at
			 * least the Linux USB stack likes to send a number of
			 * resets in a row :(
			 */
			dev->dfu_state = DFU_STATE_dfuMANIFEST_WAIT_RST;
			dev->dfu_state = DFU_STATE_appIDLE;
			break;
		default:
			dev->dfu_state = DFU_STATE_dfuERROR;
			return RET_STALL;
		}
		break;
	case DFU_STATE_dfuDNLOAD_SYNC:
		switch (ctrl->bRequest) {
		case USB_REQ_DFU_GETSTATUS:
			handle_getstatus(req);
			return RET_STAT_LEN;
			/* FIXME: state transition depending
			 * on block completeness */
		case USB_REQ_DFU_GETSTATE:
			handle_getstate(req);
			break;
		default:
			dev->dfu_state = DFU_STATE_dfuERROR;
			return RET_STALL;
		}
		break;
	case DFU_STATE_dfuDNBUSY:
		switch (ctrl->bRequest) {
		case USB_REQ_DFU_GETSTATUS:
			/* FIXME: only accept getstatus if bwPollTimeout
			 * has elapsed */
			handle_getstatus(req);
			return RET_STAT_LEN;
		default:
			dev->dfu_state = DFU_STATE_dfuERROR;
			return RET_STALL;
		}
		break;
	case DFU_STATE_dfuDNLOAD_IDLE:
		switch (ctrl->bRequest) {
		case USB_REQ_DFU_DNLOAD:
			dev->dfu_state = DFU_STATE_dfuDNLOAD_SYNC;
			return handle_dnload(dev, len);
		case USB_REQ_DFU_ABORT:
			dev->dfu_state = DFU_STATE_dfuIDLE;
			return RET_ZLP;
		case USB_REQ_DFU_GETSTATUS:
			handle_getstatus(req);
			return RET_STAT_LEN;
		case USB_REQ_DFU_GETSTATE:
			handle_getstate(req);
			break;
		default:
			dev->dfu_state = DFU_STATE_dfuERROR;
			return RET_STALL;
		}
		break;
	case DFU_STATE_dfuMANIFEST_SYNC:
		switch (ctrl->bRequest) {
		case USB_REQ_DFU_GETSTATUS:
			/* We're MainfestationTolerant */
			dev->dfu_state = DFU_STATE_dfuIDLE;
			handle_getstatus(req);
			return RET_STAT_LEN;
		case USB_REQ_DFU_GETSTATE:
			handle_getstate(req);
			break;
		default:
			dev->dfu_state = DFU_STATE_dfuERROR;
			return RET_STALL;
		}
		break;
	case DFU_STATE_dfuMANIFEST:
		/* we should never go here */
		dev->dfu_state = DFU_STATE_dfuERROR;
		return RET_STALL;
	case DFU_STATE_dfuMANIFEST_WAIT_RST:
		/* we should never go here */
		break;
	case DFU_STATE_dfuUPLOAD_IDLE:
		switch (ctrl->bRequest) {
		case USB_REQ_DFU_UPLOAD:
			return handle_upload(req, len);
		case USB_REQ_DFU_ABORT:
			dev->dfu_state = DFU_STATE_dfuIDLE;
			/* no zlp? */
			return RET_ZLP;
		case USB_REQ_DFU_GETSTATUS:
			handle_getstatus(req);
			return RET_STAT_LEN;
		case USB_REQ_DFU_GETSTATE:
			handle_getstate(req);
			break;
		default:
			dev->dfu_state = DFU_STATE_dfuERROR;
			return RET_STALL;
		}
		break;
	case DFU_STATE_dfuERROR:
		switch (ctrl->bRequest) {
		case USB_REQ_DFU_GETSTATUS:
			handle_getstatus(req);
			return RET_STAT_LEN;
		case USB_REQ_DFU_GETSTATE:
			handle_getstate(req);
			break;
		case USB_REQ_DFU_CLRSTATUS:
			dev->dfu_state = DFU_STATE_dfuIDLE;
			dev->dfu_status = DFU_STATUS_OK;
			/* no zlp? */
			return RET_ZLP;
		default:
			dev->dfu_state = DFU_STATE_dfuERROR;
			return RET_STALL;
		}
		break;
	default:
		return -1;
	}

	return 0;
}

/*
 *
 * USB gadget
 *
 */
static inline bool is_runtime(struct dfu_dev *dev)
{
	return dev->dfu_state == DFU_STATE_appIDLE ||
		dev->dfu_state == DFU_STATE_appDETACH;
}

static void dfu_reset_config(struct dfu_dev *dev)
{
	if (dev->config == 0)
		return;

	DBG(dev, "reset config\n");

	dev->config = 0;
	atomic_set(&dev->dnload_count, 0);
	atomic_set(&dev->upload_count, 0);
	//del_timer(&dev->resume);

	reset_context(dev->entities[dev->altsetting].ctx);
}

static int dfu_set_config(struct dfu_dev *dev, unsigned number)
{
	int result = 0;
	struct usb_gadget *gadget = dev->gadget;
	char *speed;
	if (number == dev->config)
		return 0;

	dfu_reset_config(dev);

	if (DFU_CONFIG_VAL != number) {
		result = -EINVAL;
		return result;
	}

	switch (gadget->speed) {
	case USB_SPEED_LOW:
		speed = "low";
		break;
	case USB_SPEED_FULL:
		speed = "full";
		break;
	case USB_SPEED_HIGH:
		speed = "high";
		break;
	default:
		speed = "?";
		break;
	}

	dev->config = number;
	INFO(dev, "%s speed config #%d: %s\n", speed, number, dfu_name);
	return result;
}

static int
dfu_setup(struct usb_function *f,
			 const struct usb_ctrlrequest *ctrl)
{
	struct dfu_dev *dev = dfu_from_func(f);
	struct usb_request *req = dev->req;
	int value = -EOPNOTSUPP;
	u16 w_length = le16_to_cpu(ctrl->wLength);

	req->zero = 0;
	req->complete = empty_complete;

	value = dfu_handle(dev, dev->gadget, ctrl);
	if (value < 0)
		return 0;

	/* respond with data transfer before status phase? */
	if (value >= 0) {
		req->length = value;
		req->zero = value < w_length;
		value = usb_ep_queue(dev->gadget->ep0, req, GFP_ATOMIC);
		if (value < 0) {
			DBG(dev, "ep_queue --> %d\n", value);
			req->status = 0;
		}
	}

	/* device either stalls (value < 0) or reports success */
	return value;
}

static void empty_complete(struct usb_ep *ep, struct usb_request *req)
{
	/* intentionally empty */
}

static int dfu_prepare_function(struct dfu_dev *dev, int n)
{
	struct usb_interface_descriptor *d;
	int i = 0;

	dev->functions = kzalloc((ALTSETTING_BASE + n + 2) *
				sizeof(struct usb_descriptor_header *),
				GFP_KERNEL);
	if (!dev->functions)
		goto enomem;

	for (i = 0; i < n; ++i) {
		d = kzalloc(sizeof(*d), GFP_KERNEL);
		if (!d)
			goto enomem;

		d->bLength =		sizeof(*d);
		d->bDescriptorType =	USB_DT_INTERFACE;
		d->bAlternateSetting =	i;
		d->bNumEndpoints =	0;
		d->bInterfaceClass =	USB_CLASS_APP_SPEC;
		d->bInterfaceSubClass =	1;
		d->bInterfaceProtocol =	2;
		d->iInterface =		DFU_STR_BASE + i;

		dev->functions[ALTSETTING_BASE + i] =
			(struct usb_descriptor_header *)d;
	}

	dev->functions[i] = (struct usb_descriptor_header *)&dfu_func;
	i++;
	dev->functions[i] = NULL;

	return 1;

enomem:
	while (i) {
		kfree(dev->functions[--i + ALTSETTING_BASE]);
		dev->functions[i + ALTSETTING_BASE] = NULL;
	}
	kfree(dev->functions);

	return 0;
}

static int
dfu_prepare_strings(struct dfu_dev *dev, struct dfu_entity *f, int n)
{
	int i = 0;

	dev->strings = kzalloc((STRING_ALTSETTING_BASE + n + 1) *
				sizeof(struct usb_string),
				GFP_KERNEL);
	if (!dev->strings)
		goto enomem;

#if 0
	dev->strings[0].id = STRING_MANUFACTURER;
	dev->strings[0].s = manufacturer;
	dev->strings[1].id = STRING_PRODUCT;
	dev->strings[1].s = longname;
	dev->strings[2].id = STRING_SERIAL;
	dev->strings[2].s = serial;

	dev->strings[STRING_DFU_NAME].id = STRING_DFU_NAME;
	dev->strings[STRING_DFU_NAME].s = dfu_name;
#endif

	for (i = 0; i < n; ++i) {
		char *s;

		dev->strings[STRING_ALTSETTING_BASE + i].id = DFU_STR_BASE + i;
		s = kzalloc(strlen(f[i].name) + 1, GFP_KERNEL);
		if (!s)
			goto enomem;

		strcpy(s, f[i].name);
		dev->strings[STRING_ALTSETTING_BASE + i].s = s;
	}
	dev->strings[STRING_ALTSETTING_BASE + i].id = 0;
	dev->strings[STRING_ALTSETTING_BASE + i].s = NULL;

	return 1;

enomem:
	while (i) {
		kfree((void *)dev->strings[--i + STRING_ALTSETTING_BASE].s);
		dev->strings[i + STRING_ALTSETTING_BASE].s = NULL;
	}
	kfree(dev->strings);

	return 0;
}

static void empty_release(struct device *dev)
{
	/* intentionally empty */
}

static void dfu_release(struct kref *ref)
{
	struct dfu_dev *dfu = container_of(ref, struct dfu_dev, ref);

	kfree(dfu->entities);
	kfree(dfu->contexts);
	kfree(dfu);
}

static void release_dev(struct device *dev)
{

}

static void dfu_unbind(struct usb_configuration *c, struct usb_function *f)
{
	struct dfu_dev *dev = dfu_from_func(f);
	int i;

	DBG(dev, "unbind\n");

	if (dev->strings) {
		i = num_entities;
		while (i) {
			kfree((void *)
				  dev->strings[--i + STRING_ALTSETTING_BASE].s);
			dev->strings[i + STRING_ALTSETTING_BASE].s = NULL;
		}
		kfree(dev->strings);
	}
	if (dev->functions) {
		i = num_entities;
		while (i) {
			kfree(dev->functions[--i + ALTSETTING_BASE]);
			dev->functions[i + ALTSETTING_BASE] = NULL;
		}
		kfree(dev->functions);
	}
	/* we've already been disconnected ... no i/o is active */
	if (dev->req) {
		dev->req->length = USB_BUFSIZ;
		kfree(dev->req->buf);
		usb_ep_free_request(dev->gadget->ep0, dev->req);
	}
	if (dev->thr_rq) {
		dev->thr_rq->length = USB_BUFSIZ;
		kfree(dev->thr_rq->buf);
		usb_ep_free_request(dev->gadget->ep0, dev->thr_rq);
	}
	//del_timer_sync(&dev->resume);
	//set_gadget_data(gadget, NULL);
	usb_free_all_descriptors(&dev->function);

	for (i = 0; i < num_entities; ++i) {
		if (dev->contexts[i].fp) {
			filp_close(dev->contexts[i].fp, current->files);
			dev->contexts[i].fp = NULL;
		}

		if (dev->contexts[i].sysfs_attr)
			device_remove_file(&dev->contexts[i].dev,
					   &dev_attr_fname);

		if (dev->contexts[i].registered) {
			device_unregister(&dev->contexts[i].dev);
		}
	}

	if (dev->sysfs_dfu_reg) {
		device_unregister(&dev->sysfs_dfu);
	}

	if (!test_bit(TERMINATED, &dev->atomic_flags)) {
		send_sig_info(SIGKILL, SEND_SIG_FORCED, dev->thread);
		wait_for_completion(&dev->thread_completion);
		complete(&dev->thread_completion);
	}
}

#if 0
static void dfu_autoresume(unsigned long _dev)
{
	struct dfu_dev *dev = (struct dfu_dev *) _dev;
	int status;

	if (dev->gadget->speed != USB_SPEED_UNKNOWN) {
		status = usb_gadget_wakeup(dev->gadget);
		DBG(dev, "wakeup --> %d\n", status);
	}
}
#endif

static int dfu_bind(struct usb_configuration *c, struct usb_function *f)
{
	struct dfu_dev *dev = dfu_from_func(f);
	struct usb_string	*us;
	int	status, rc;
	long i;

	dev->gadget = c->cdev->gadget;

	usb_ep_autoconfig_reset(dev->gadget);

	device_desc.bcdDevice = cpu_to_le16(0x0200);

	spin_lock_init(&dev->lock);

	//timer_setup(&dev->resume);
	//dev->resume.function = dfu_autoresume;
	//dev->resume.data = (unsigned long) dev;

	dev->req = usb_ep_alloc_request(dev->gadget->ep0, GFP_KERNEL);
	if (!dev->req)
		goto enomem;
	dev->req->buf = kmalloc(USB_BUFSIZ, GFP_KERNEL);
	if (!dev->req->buf)
		goto enomem;
	dev->req->complete = empty_complete;

	dev->thr_rq = usb_ep_alloc_request(dev->gadget->ep0, GFP_KERNEL);
	if (!dev->thr_rq)
		goto enomem;
	dev->thr_rq->buf = kmalloc(USB_BUFSIZ, GFP_KERNEL);
	if (!dev->thr_rq->buf)
		goto enomem;
	dev->thr_rq->complete = empty_complete;

	device_desc.bMaxPacketSize0 = dev->gadget->ep0->maxpacket;

	if (gadget_is_dualspeed(dev->gadget))
		dev_qualifier.bMaxPacketSize0 = device_desc.bMaxPacketSize0;

	usb_gadget_set_selfpowered(dev->gadget);

	dev->dfu_state = DFU_STATE_appIDLE;
	dev->dfu_status = DFU_STATUS_OK;

	if (!dfu_prepare_function(dev, num_entities))
		goto enomem;

	if (!dfu_prepare_strings(dev, dev->entities, num_entities))
		goto enomem;

	stringtab_runtime.strings = dev->strings;

	us = usb_gstrings_attach(c->cdev, dfu_strings_array,
				 num_entities + 1);


	/* allocate instance-specific interface IDs */
	status = usb_interface_id(c, f);
	if (status < 0)
		goto enomem;

	dfu_intf_runtime.bInterfaceNumber = status;

	status = usb_assign_descriptors(f, dev->functions, dev->functions,
			dev->functions, NULL);
	if (status)
		goto enomem;

	dev->gadget->ep0->driver_data = dev;
	dev->req->context = dev;
	dev->thr_rq->context = dev;

	snprintf(manufacturer, sizeof manufacturer, "%s %s with %s",
		init_utsname()->sysname, init_utsname()->release,
		dev->gadget->name);

	atomic_set(&dev->dnload_count, 0);
	atomic_set(&dev->upload_count, 0);
	//init_completion(&dev->dnload_completion);
	init_completion(&dev->upload_completion);

	dev->sysfs_dfu.parent = &dev->gadget->dev;
	dev->sysfs_dfu.driver = dev->gadget->dev.driver;
	dev->sysfs_dfu.release = empty_release;
	dev_set_name(&dev->sysfs_dfu, "dfu");
	dev_set_drvdata(&dev->sysfs_dfu, (void *) dev);
	rc = device_register(&dev->sysfs_dfu);
	if (rc)
		printk("sysfs device creation failed\n");
	else {
		printk("device_register num_entities = %u\n", num_entities);
		for (i = 0; i < num_entities; ++i) {
			mutex_init(&dev->contexts[i].file_mutex);
			dev->contexts[i].dev.parent = &dev->sysfs_dfu;
			dev->contexts[i].dev.driver = dev->gadget->dev.driver;
			dev->contexts[i].dev.release = release_dev;
			dev_set_name(&dev->contexts[i].dev, "alt%ld", i);
			dev_set_drvdata(&dev->contexts[i].dev, (void *) i);
			rc = device_register(&dev->contexts[i].dev);
			if (rc) {
				printk("device_register fail for "
					   "alt%ld\n", i);
			} else {
				dev->contexts[i].registered = 1;
				rc = device_create_file(&dev->contexts[i].dev,
							&dev_attr_fname);
				if (rc)
					printk("device_create_file "
						   "fail for alt%ld\n", i);
				else {
					dev->contexts[i].sysfs_attr = 1;
					kref_get(&dev->ref);
				}
			}
		}
		dev->sysfs_dfu_reg = 1;
	}

	set_bit(REGISTERED, &dev->atomic_flags);
	clear_bit(TERMINATED, &dev->atomic_flags);

	dev->thread = kthread_create(dfu_storage_thread, dev, "dfu-stor");
	wake_up_process(dev->thread);
	return 0;

enomem:
	complete(&dev->thread_completion);
	return -ENOMEM;
}

static void dfu_free_inst(struct usb_function_instance *fi)
{
	struct f_dfu_opts *opts;

	opts = dfu_opts_from_func_inst(fi);
	kfree(opts);
}

static struct usb_function_instance *dfu_alloc_inst(void)
{
	struct f_dfu_opts *opts;

	opts = kzalloc(sizeof(*opts), GFP_KERNEL);
	if (!opts)
		return ERR_PTR(-ENOMEM);

	opts->func_inst.free_func_inst = dfu_free_inst;

#if 0
	for (i = 0; i < num_entities; ++i) {
		config_group_init_type_name(&opts->func_inst.group, "",
					&dfu_func_type);
	}
	config_group_init_type_name(&opts->funcs.group, "test", &dfu_func_entity);

	configfs_add_default_group(&opts->funcs.group, &opts->func_inst.group);
#endif
	return &opts->func_inst;
}

static int dfu_set_alt(struct usb_function *f, unsigned intf, unsigned alt)
{
	struct dfu_dev *f_dfu = dfu_from_func(f);

	f_dfu->altsetting = alt;
	f_dfu->dfu_state = DFU_STATE_dfuIDLE;
	f_dfu->dfu_status = DFU_STATUS_OK;

	return 0;
}

static int dfu_get_alt(struct usb_function *f, unsigned intf)
{
	struct dfu_dev *f_dfu = dfu_from_func(f);

	return f_dfu->altsetting;
}

static void dfu_disable(struct usb_function *f)
{
	struct dfu_dev *f_dfu = dfu_from_func(f);

	if (f_dfu->config == 0)
		return;

	f_dfu->config = 0;
}

static void dfu_free(struct usb_function *f)
{
	struct dfu_dev *dfu;

	dfu = container_of(f, struct dfu_dev, function);
	kfree(dfu->entities);
	kfree(dfu->contexts);
	kfree(dfu);
}

static struct usb_function *dfu_alloc(struct usb_function_instance *fi)
{
	int rc;
	struct dfu_dev *dfu;
	dfu = kzalloc(sizeof(*dfu), GFP_KERNEL);
	if (!dfu)
		return ERR_PTR(-ENOMEM);

	dfu->entities = kzalloc(sizeof(struct dfu_entity) * num_entities,
					GFP_KERNEL);
	if (!dfu->entities)
		goto dfu_alloc_rollback;

	dfu->contexts = kzalloc(sizeof(struct dfu_entity_ctx) * num_entities,
					GFP_KERNEL);
	if (!dfu->contexts)
		goto entities_alloc_rollback;

	kref_init(&dfu->ref);

	dfu->function.name	= DFU_DRIVER_DESC;
	dfu->function.bind	= dfu_bind;
	dfu->function.unbind	= dfu_unbind;
	dfu->function.setup	= dfu_setup;
	dfu->function.get_alt	= dfu_get_alt;
	dfu->function.set_alt	= dfu_set_alt;
	dfu->function.disable	= dfu_disable;
	//the_dfu = dfu;
	dfu->function.free_func	= dfu_free;

	rc = build_entities(dfu->entities, dfu->contexts, num_entities);

	if (rc) {
		kref_put(&dfu->ref, dfu_release);
		return ERR_PTR(rc);;
	}

	init_completion(&dfu->thread_completion);
	init_waitqueue_head(&dfu->io_wait);

	return &dfu->function;

entities_alloc_rollback:
	kfree(dfu->entities);


dfu_alloc_rollback:
	kfree(dfu);

	return ERR_PTR(-ENOMEM);
}


DECLARE_USB_FUNCTION_INIT(dfu, dfu_alloc_inst, dfu_alloc);

MODULE_AUTHOR("Andrzej Pietrasiewicz");
MODULE_LICENSE("GPL");
