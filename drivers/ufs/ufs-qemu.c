// SPDX-License-Identifier: GPL-2.0+
/* QEMU system bus UFS host controller. */

#include <dm.h>
#include <scsi.h>
#include "ufs.h"

static int ufs_qemu_link_startup(struct ufs_hba *hba,
				 enum ufs_notify_change_status status)
{
	u32 mode;
	int ret;

	if (status != POST_CHANGE)
		return 0;

	/* Both PWM and HS link startup use one lane at Gear 1. */
	ret = ufshcd_dme_get(hba, UIC_ARG_MIB(PA_PWRMODE), &mode);
	if (ret)
		return ret;
	if (mode == (SLOWAUTO_MODE << PWRMODE_RX_OFFSET | SLOWAUTO_MODE))
		return 0;
	if (mode != (FAST_MODE << PWRMODE_RX_OFFSET | FAST_MODE))
		return -EINVAL;

	hba->pwr_info.pwr_rx = FAST_MODE;
	hba->pwr_info.pwr_tx = FAST_MODE;
	return ufshcd_dme_get(hba, UIC_ARG_MIB(PA_HSSERIES),
			      &hba->pwr_info.hs_rate);
}

static int ufs_qemu_max_pwr(struct ufs_hba *hba,
			    struct ufs_pwr_mode_info *pwr)
{
	if (pwr->info.gear_tx == UFS_HS_G5)
		return ufshcd_dme_configure_adapt(hba, UFS_HS_G5,
						  PA_INITIAL_ADAPT);
	return 0;
}

static struct ufs_hba_ops ufs_qemu_ops = {
	.link_startup_notify = ufs_qemu_link_startup,
	.get_max_pwr_mode = ufs_qemu_max_pwr,
};

static int ufs_qemu_probe(struct udevice *dev)
{
	struct scsi_plat *plat;
	struct udevice *scsi;
	int ret;

	ret = ufshcd_probe(dev, &ufs_qemu_ops);
	if (ret)
		return ret;

	/* QEMU advertises 32 standard LUs in the geometry descriptor. */
	device_find_first_child(dev, &scsi);
	plat = dev_get_uclass_plat(scsi);
	plat->max_lun = 32;
	return 0;
}

static const struct udevice_id ufs_qemu_ids[] = {
	{ .compatible = "qemu,ufs-hci" },
	{ }
};

U_BOOT_DRIVER(ufs_qemu) = {
	.name = "ufs_qemu",
	.id = UCLASS_UFS,
	.of_match = ufs_qemu_ids,
	.probe = ufs_qemu_probe,
};
