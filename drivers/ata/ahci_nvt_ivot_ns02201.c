/*
 * AHCI SATA platform driver for NOVATEK IVOT SOCs
 *
 * Copyright (C) 2023 NOVATEK
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2, or (at your option)
 * any later version.
 */

#include "ahci_nvt_ivot_ns02201.h"

static const struct ata_port_info ahci_port_info = {
	.flags		= AHCI_FLAG_COMMON,
	.pio_mask	= ATA_PIO4,
	.udma_mask	= ATA_UDMA6,
	.port_ops	= &ahci_platform_ops,
};

/****************************
 *    Override Prototype    *
 ****************************/
/* Override [sata_link_resume] */
static int nvt_ahci_hardreset(struct ata_link *link, unsigned int *class,
			  unsigned long deadline);
int nvt_sata_link_hardreset(struct ata_link *link, const unsigned long *timing,
			unsigned long deadline,
			bool *online, int (*check_ready)(struct ata_link *));
int nvt_sata_link_resume(struct ata_link *link, const unsigned long *params,
		     unsigned long deadline);
int nvt_ata_std_prereset(struct ata_link *link, unsigned long deadline);

int nvt_pmp_sata_std_hardreset(struct ata_link *link, unsigned int *class,
			      unsigned long deadline);
int nvt_pmp_sata_link_hardreset(struct ata_link *link, const unsigned long *timing,
			unsigned long deadline,
			bool *online, int (*check_ready)(struct ata_link *));

static struct ata_port_operations nvt_ahci_ops = {
	.inherits				= &ahci_platform_ops,

	/* Override with NOVATEK solutions */
	.prereset               = nvt_ata_std_prereset,
	.hardreset              = nvt_ahci_hardreset,
	.pmp_hardreset          = nvt_pmp_sata_std_hardreset,
};

static const struct ata_port_info nvt_ahci_port_info = {
	.flags		= AHCI_FLAG_COMMON,
	.pio_mask	= ATA_PIO4,
	.udma_mask	= ATA_UDMA6,
	.port_ops	= &nvt_ahci_ops,
};

static int ki_mode = 1;
module_param(ki_mode, int, 0444);
MODULE_PARM_DESC(ki_mode, "Enable CDR reset mechanism; the negotiation timeout is 873.8 us");

static unsigned long ki_mode_oob_delay = 10000;
module_param(ki_mode_oob_delay, ulong, 0444);
MODULE_PARM_DESC(ki_mode_oob_delay, "Set the delay(ns) for OOB");

static unsigned long ki_mode_rst_delay = 55000;
module_param(ki_mode_rst_delay, ulong, 0444);
MODULE_PARM_DESC(ki_mode_rst_delay, "Set the delay(ns) for CDR reset; the ALIGN timeout is 54.6 us)");

static int ki_dump = 0;
module_param(ki_dump, int, 0444);
MODULE_PARM_DESC(ki_dump, "Enable ki dump");

static int aeq_man_en = 1;
module_param(aeq_man_en, int, 0444);
MODULE_PARM_DESC(aeq_man_en, "Enable manual AEQ");

static unsigned long aeq_reset_delay = 5000;
module_param(aeq_reset_delay, ulong, 0444);
MODULE_PARM_DESC(aeq_reset_delay, "Set the delay(ns) for AEQ reset");

#ifdef CONFIG_AHCI_NVT_IVOT_CMB
static int nvt_ahci_hflag = AHCI_HFLAG_YES_NCQ | AHCI_HFLAG_NO_FBS;
module_param_named(nvt_ahci_hflag, nvt_ahci_hflag, int, 0444);
MODULE_PARM_DESC(nvt_ahci_hflag, "nvt_ahci_hflag");
#else
static int nvt_ahci_hflag = AHCI_HFLAG_YES_NCQ | AHCI_HFLAG_YES_FBS;
module_param_named(nvt_ahci_hflag, nvt_ahci_hflag, int, 0444);
MODULE_PARM_DESC(nvt_ahci_hflag, "nvt_ahci_hflag");
#endif

static void nvt_sata_phy_write(u32 val, void __iomem *phy_reg)
{
	writel(val, phy_reg);
}

static u32 nvt_sata_phy_read(void __iomem *phy_reg)
{
	u32 val = 0;

	val = readl(phy_reg);

	return val;
}

const struct ata_port_info *nvt_ahci_get_port_info(
		struct platform_device *pdev, struct ahci_host_priv *hpriv)
{
	struct device *dev = &pdev->dev;
	struct nvt_ahci_plat_data *plat_data;
    struct resource *mem;

	/* Enable/Disable FBS */
	hpriv->flags |= nvt_ahci_hflag;

	plat_data = devm_kzalloc(dev, sizeof(*plat_data), GFP_KERNEL);
	if (!plat_data)
		return &ahci_port_info;

	/* Get sideband base */
	mem = platform_get_resource(pdev, IORESOURCE_MEM, 1);
    if (!mem) {
        return &ahci_port_info;
    }

	plat_data->top_va_base= devm_ioremap_resource(dev, mem);
	if (IS_ERR(plat_data->top_va_base))
		return &ahci_port_info;

	/* Get phy base */
	mem = platform_get_resource(pdev, IORESOURCE_MEM, 2);
    if (!mem) {
        return &ahci_port_info;
    }

	plat_data->phy_va_base= devm_ioremap_resource(dev, mem);
	if (IS_ERR(plat_data->phy_va_base))
		return &ahci_port_info;

	hpriv->em_loc = 0;
	hpriv->em_buf_sz = 4;
	hpriv->em_msg_type = EM_MSG_TYPE_LED;
	hpriv->plat_data = plat_data;

	return &nvt_ahci_port_info;
}
EXPORT_SYMBOL(nvt_ahci_get_port_info);

/****************************
 *    Override Implement    *
 ****************************/
/* Override [sata_link_resume] */
static int nvt_ahci_hardreset(struct ata_link *link, unsigned int *class,
		      unsigned long deadline)
{
	const unsigned long *timing = sata_ehc_deb_timing(&link->eh_context);
	struct ata_port *ap = link->ap;
	struct ahci_port_priv *pp = ap->private_data;
	struct ahci_host_priv *hpriv = ap->host->private_data;
	u8 *d2h_fis = pp->rx_fis + RX_FIS_D2H_REG;
	struct ata_taskfile tf;
	bool online;
	int rc;

	DPRINTK("ENTER\n");

	hpriv->stop_engine(ap);

	/* clear D2H reception area to properly wait for D2H FIS */
	ata_tf_init(link->device, &tf);
	tf.command = ATA_BUSY;
	ata_tf_to_fis(&tf, 0, 0, d2h_fis);

	rc = nvt_sata_link_hardreset(link, timing, deadline, &online,
				 ahci_check_ready);

	hpriv->start_engine(ap);

	if (online)
		*class = ahci_dev_classify(ap);

	DPRINTK("EXIT, rc=%d, class=%u\n", rc, *class);
	return rc;
}

int nvt_sata_link_hardreset(struct ata_link *link, const unsigned long *timing,
			unsigned long deadline,
			bool *online, int (*check_ready)(struct ata_link *))
{
	u32 scontrol;
	int rc;

	DPRINTK("ENTER\n");

	if (online)
		*online = false;

	if (nvt_sata_set_spd_needed(link)) {
		/* SATA spec says nothing about how to reconfigure
		 * spd.  To be on the safe side, turn off phy during
		 * reconfiguration.  This works for at least ICH7 AHCI
		 * and Sil3124.
		 */
		if ((rc = sata_scr_read(link, SCR_CONTROL, &scontrol)))
			goto out;

		scontrol = (scontrol & 0x0f0) | 0x304;

		if ((rc = sata_scr_write(link, SCR_CONTROL, scontrol)))
			goto out;

		sata_set_spd(link);
	}

	/* issue phy wake/reset */
	if ((rc = sata_scr_read(link, SCR_CONTROL, &scontrol)))
		goto out;

	scontrol = (scontrol & 0x0f0) | 0x301;

	if ((rc = sata_scr_write_flush(link, SCR_CONTROL, scontrol)))
		goto out;

	/* Couldn't find anything in SATA I/II specs, but AHCI-1.1
	 * 10.4.2 says at least 1 ms.
	 */
	ata_msleep(link->ap, 1);

	/* bring link back */
	rc = nvt_sata_link_resume(link, timing, deadline);
	if (rc)
		goto out;
	/* if link is offline nothing more to do */
	if (nvt_ata_phys_link_offline(link))
		goto out;

	/* Link is online.  From this point, -ENODEV too is an error. */
	if (online)
		*online = true;

	if (sata_pmp_supported(link->ap) && ata_is_host_link(link)) {
		/* If PMP is supported, we have to do follow-up SRST.
		 * Some PMPs don't send D2H Reg FIS after hardreset if
		 * the first port is empty.  Wait only for
		 * ATA_TMOUT_PMP_SRST_WAIT.
		 */
		if (check_ready) {
			unsigned long pmp_deadline;

			pmp_deadline = ata_deadline(jiffies,
						    ATA_TMOUT_PMP_SRST_WAIT);
			if (time_after(pmp_deadline, deadline))
				pmp_deadline = deadline;
			nvt_ata_wait_ready(link, pmp_deadline, check_ready);
		}
		rc = -EAGAIN;
		goto out;
	}

	rc = 0;
	if (check_ready)
		rc = nvt_ata_wait_ready(link, deadline, check_ready);
 out:
	if (rc && rc != -EAGAIN) {
		/* online is set iff link is online && reset succeeded */
		if (online)
			*online = false;
		ata_link_err(link, "COMRESET failed (errno=%d)\n", rc);
	}
	DPRINTK("EXIT, rc=%d\n", rc);
	return rc;
}

#define KI_MEM_SIZE  1000
u32 ki_mem[2][KI_MEM_SIZE] = {{0}, {0}};
u64 wake_t = 0;

static DEFINE_SPINLOCK(link_resume_lock);
int nvt_sata_link_resume(struct ata_link *link, const unsigned long *params,
		     unsigned long deadline)
{
	int tries = ATA_LINK_RESUME_TRIES;
	u32 scontrol, serror;
	int rc;
	unsigned long flags;

	if ((rc = sata_scr_read(link, SCR_CONTROL, &scontrol)))
		return rc;

	/*
	 * Writes to SControl sometimes get ignored under certain
	 * controllers (ata_piix SIDPR).  Make sure DET actually is
	 * cleared.
	 */
	do {
		if (ki_mode && ata_is_host_link(link)) {
			/* Lock for atomic */
			spin_lock_irqsave(&link_resume_lock, flags);
		}

		scontrol = (scontrol & 0x0f0) | 0x300;
		if ((rc = sata_scr_write(link, SCR_CONTROL, scontrol))) {
			if (ki_mode && ata_is_host_link(link)) {
				/* Unlock */
				spin_unlock_irqrestore(&link_resume_lock, flags);
			}
			return rc;
		}

		if (ki_mode) {
			struct ata_port *ap = link->ap;
			struct ahci_host_priv *hpriv = ap->host->private_data;
			struct nvt_ahci_plat_data *plat_data = hpriv->plat_data;
			int ki_idx = 0;
			u32 val = 0;
			u32 round = 0;
			u32 sstatus;
			u64 curr_t = 0;
			u64 rc_t = 0;
			u32 cal_count = 0;
			u32 r = 0;
			u32 c[2] = {0, 0};
			u32 rc_idx = 0;
			bool cdr_reset_done = false;
			bool aeq_reset_done = false;

			if (ata_is_host_link(link)) {
				/* The delay for OOB */
				curr_t = ktime_get_real_ns();
				rc_t = curr_t;
				writel(0x1 << 18, (hpriv->mmio + 0x130));

				while ((ktime_get_real_ns() - curr_t) < ki_mode_oob_delay) {
					if ((ktime_get_real_ns() - rc_t) >= 1000){
						rc_t = ktime_get_real_ns();
						val = readl(hpriv->mmio + 0x130);

						if (val & (0x1 << 18)) {
							wake_t = ktime_get_real_ns() - curr_t;
							break;
						}
					}
				}

				do {
					/* The delay for CDR reset */
					curr_t = ktime_get_real_ns();

					while ((ktime_get_real_ns() - curr_t) < ki_mode_rst_delay) {
						if (round != 0) {
							if (!cdr_reset_done) {
								/* CDR reset */
								nvt_sata_phy_write(0x01, (plat_data->phy_va_base + 0x3fc));

								val = nvt_sata_phy_read((plat_data->phy_va_base + 0x164));
								val &= ~(0xFF);
								nvt_sata_phy_write(val,(plat_data->phy_va_base + 0x164));

								val = nvt_sata_phy_read((plat_data->phy_va_base + 0x164));
								val |= (0x80);
								nvt_sata_phy_write(val,(plat_data->phy_va_base + 0x164));

								cdr_reset_done = true;
							}

							if (aeq_man_en) {
								u64 aeq_t = ktime_get_real_ns() - curr_t;

								if (aeq_t >= aeq_reset_delay && !aeq_reset_done) {
									/* AEQ reset */
									nvt_sata_phy_write(0x01, (plat_data->phy_va_base + 0x3fc));

									nvt_sata_phy_write(0x00, (plat_data->phy_va_base + 0x0a4));
									nvt_sata_phy_write(0x08, (plat_data->phy_va_base + 0x0a4));

									nvt_sata_phy_write(0x02, (plat_data->phy_va_base + 0x0a4));
									nvt_sata_phy_write(0x0a, (plat_data->phy_va_base + 0x0a4));

									aeq_reset_done = true;
								}
							}
						}

						nvt_sata_phy_write(0x02, (plat_data->phy_va_base + 0x3fc));
						val = readl(plat_data->phy_va_base + 0x088);
						if (val) {
							if (ki_idx < KI_MEM_SIZE) {
								/* Record ki variation */
								if (ki_idx == 0 || (val != ki_mem[0][ki_idx - 1]) || round != ki_mem[1][ki_idx - 1]) {
									ki_mem[0][ki_idx] = val;
									ki_mem[1][ki_idx] = round;
									ki_idx++;
								}
							}
						}
						cal_count++;
					}

					cdr_reset_done = false;
					if (aeq_man_en) {
						aeq_reset_done = false;
					}

					round++;

					if (sata_scr_read(link, SCR_STATUS, &sstatus))
						break;

					/* Check link */
					if ((sstatus & 0x103) == 0x103)
						break;
				} while (round < 15);
			}

			if (ata_is_host_link(link)) {
				/* Unlock */
				spin_unlock_irqrestore(&link_resume_lock, flags);
			}

			if (ki_dump) {
				int j = 0;
				for (j = 0; j < min(ki_idx, KI_MEM_SIZE); j++) {
					ata_link_err(link, "[KI_DUMP] sata phy KI[%d]: 0x%08x, round: %u\r\n", j, ki_mem[0][j], ki_mem[1][j]);
				}
				ata_link_err(link, "[KI_DUMP] cal_count: %u, oob_delay: %llu , rst_delay: %lu\r\n", cal_count, wake_t, ki_mode_rst_delay);

				for(rc_idx = 0; rc_idx < 3; rc_idx++) {
					nvt_sata_phy_write(0x02, (plat_data->phy_va_base + 0x3fc));

					/* Read resistor value */
					r = readl(plat_data->phy_va_base + 0x01c);

					/* Read capacitance value */
					c[0] = readl(plat_data->phy_va_base + 0x004);
					c[1] = readl(plat_data->phy_va_base + 0x008);

					ata_link_err(link, "[KI_DUMP] rc_idx: %d, 0x201c: 0x%x(r[0][1]), 0x2004: 0x%x(c[0]), 0x2008: 0x%x(c[1])\r\n", rc_idx, r, c[0], c[1]);
				}
			}
		}

		/*
		 * Some PHYs react badly if SStatus is pounded
		 * immediately after resuming.  Delay 200ms before
		 * debouncing.
		 */
		if (!(link->flags & ATA_LFLAG_NO_DB_DELAY))
			ata_msleep(link->ap, 200);

		/* is SControl restored correctly? */
		if ((rc = sata_scr_read(link, SCR_CONTROL, &scontrol)))
			return rc;
	} while ((scontrol & 0xf0f) != 0x300 && --tries);

	if ((scontrol & 0xf0f) != 0x300) {
		ata_link_warn(link, "failed to resume link (SControl %X)\n",
			     scontrol);
		return 0;
	}

	if (tries < ATA_LINK_RESUME_TRIES)
		ata_link_warn(link, "link resume succeeded after %d retries\n",
			      ATA_LINK_RESUME_TRIES - tries);

	if ((rc = sata_link_debounce(link, params, deadline)))
		return rc;

	/* clear SError, some PHYs require this even for SRST to work */
	if (!(rc = sata_scr_read(link, SCR_ERROR, &serror)))
		rc = sata_scr_write(link, SCR_ERROR, serror);

	return rc != -EINVAL ? rc : 0;
}

int nvt_ata_std_prereset(struct ata_link *link, unsigned long deadline)
{
	struct ata_port *ap = link->ap;
	struct ata_eh_context *ehc = &link->eh_context;
	const unsigned long *timing = sata_ehc_deb_timing(ehc);
	int rc;

	/* if we're about to do hardreset, nothing more to do */
	if (ehc->i.action & ATA_EH_HARDRESET)
		return 0;

	/* if SATA, resume link */
	if (ap->flags & ATA_FLAG_SATA) {
		rc = nvt_sata_link_resume(link, timing, deadline);
		/* whine about phy resume failure but proceed */
		if (rc && rc != -EOPNOTSUPP)
			ata_link_warn(link,
				      "failed to resume link for reset (errno=%d)\n",
				      rc);
	}

	/* no point in trying softreset on offline link */
	if (nvt_ata_phys_link_offline(link))
		ehc->i.action &= ~ATA_EH_SOFTRESET;

	return 0;
}

int nvt_pmp_sata_std_hardreset(struct ata_link *link, unsigned int *class,
		       unsigned long deadline)
{
	const unsigned long *timing = sata_ehc_deb_timing(&link->eh_context);
	bool online;
	int rc;

	/* do hardreset */
	rc = nvt_pmp_sata_link_hardreset(link, timing, deadline, &online, NULL);
	return online ? -EAGAIN : rc;
}

int nvt_pmp_sata_link_hardreset(struct ata_link *link, const unsigned long *timing,
			unsigned long deadline,
			bool *online, int (*check_ready)(struct ata_link *))
{
	u32 scontrol;
	int rc;

	DPRINTK("ENTER\n");

	if (online)
		*online = false;

	if (nvt_sata_set_spd_needed(link)) {
		/* SATA spec says nothing about how to reconfigure
		 * spd.  To be on the safe side, turn off phy during
		 * reconfiguration.  This works for at least ICH7 AHCI
		 * and Sil3124.
		 */
		if ((rc = sata_scr_read(link, SCR_CONTROL, &scontrol)))
			goto out;

		scontrol = (scontrol & 0x0f0) | 0x304;

		if ((rc = sata_scr_write(link, SCR_CONTROL, scontrol)))
			goto out;

		sata_set_spd(link);
	}

	/* issue phy wake/reset */
	if ((rc = sata_scr_read(link, SCR_CONTROL, &scontrol)))
		goto out;

	scontrol = (scontrol & 0x0f0) | 0x301;

	if ((rc = sata_scr_write_flush(link, SCR_CONTROL, scontrol)))
		goto out;

	/* Couldn't find anything in SATA I/II specs, but AHCI-1.1
	 * 10.4.2 says at least 1 ms.
	 */
	ata_msleep(link->ap, 1);

	/* bring link back */
	rc = sata_link_resume(link, timing, deadline);
	if (rc)
		goto out;

	/* Synopsys controller patch:
	 * Wait for second [D->H] ACK from [H->D Write(0xE8)] to avoid pmp chaotically sending a single X_RDY;
	 * this causes Synopsys controller to issue a fatal error and freeze that port.
	 */
	ata_msleep(link->ap, 1);

	/* if link is offline nothing more to do */
	if (nvt_ata_phys_link_offline(link))
		goto out;

	/* Link is online.  From this point, -ENODEV too is an error. */
	if (online)
		*online = true;

	if (sata_pmp_supported(link->ap) && ata_is_host_link(link)) {
		/* If PMP is supported, we have to do follow-up SRST.
		 * Some PMPs don't send D2H Reg FIS after hardreset if
		 * the first port is empty.  Wait only for
		 * ATA_TMOUT_PMP_SRST_WAIT.
		 */
		if (check_ready) {
			unsigned long pmp_deadline;

			pmp_deadline = ata_deadline(jiffies,
						    ATA_TMOUT_PMP_SRST_WAIT);
			if (time_after(pmp_deadline, deadline))
				pmp_deadline = deadline;
			nvt_ata_wait_ready(link, pmp_deadline, check_ready);
		}
		rc = -EAGAIN;
		goto out;
	}

	rc = 0;
	if (check_ready)
		rc = nvt_ata_wait_ready(link, deadline, check_ready);
 out:
	if (rc && rc != -EAGAIN) {
		/* online is set iff link is online && reset succeeded */
		if (online)
			*online = false;
		ata_link_err(link, "COMRESET failed (errno=%d)\n", rc);
	}
	DPRINTK("EXIT, rc=%d\n", rc);
	return rc;
}