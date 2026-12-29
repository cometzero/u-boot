// SPDX-License-Identifier: GPL-2.0+
/* Apollo QVP UFS Boot A/B selection and ESP handoff. */

#include <command.h>
#include <dm.h>
#include <image.h>
#include <malloc.h>
#include <mapmem.h>
#include <scsi.h>
#include <ufs.h>
#include <asm/unaligned.h>
#include <linux/sizes.h>

#define UFS_BOOT_WLUN	0xb0
#define UFS_SCRIPT_SIZE	SZ_64K

static int read_boot_wlun(struct udevice *scsi, void *buf)
{
	struct scsi_cmd cmd = {
		.cmd = { SCSI_READ10 },
		.cmdlen = 10,
		.lun = UFS_BOOT_WLUN,
		.dma_dir = DMA_FROM_DEVICE,
		.datalen = UFS_SCRIPT_SIZE,
		.pdata = buf,
	};
	int ret;

	/* LBA 0 of the selected Boot LU, addressed through the Boot W-LU. */
	put_unaligned_be16(UFS_SCRIPT_SIZE / SZ_4K, cmd.cmd + 7);
	ret = scsi_exec(scsi, &cmd);
	if (ret && cmd.status == S_CHECK_COND && cmd.sensedatalen >= 3 &&
	    (cmd.sense_buf[2] & 0xf) == SENSE_UNIT_ATTENTION)
		ret = scsi_exec(scsi, &cmd);

	return ret;
}

static bool valid_boot_script(const struct legacy_img_hdr *hdr, u32 selected)
{
	static const char *const scripts[] = {
		"echo Apollo UFS BootLU0\nrun boot_ufs_esp\n",
		"echo Apollo UFS BootLU1\nrun boot_ufs_esp\n",
	};
	const char *script = scripts[selected - 1];
	const u8 *data = (const u8 *)image_get_data(hdr);
	size_t len = strlen(script);

	/*
	 * A legacy CRC cannot authenticate code. Accept only the exact
	 * slot-specific handoff built into BL33, including the length table.
	 * The ESP retains the existing UEFI Secure Boot enrollment path.
	 */
	return image_check_magic(hdr) && image_check_hcrc(hdr) &&
	       image_check_type(hdr, IH_TYPE_SCRIPT) &&
	       image_get_comp(hdr) == IH_COMP_NONE &&
	       image_get_data_size(hdr) == len + 8 && image_check_dcrc(hdr) &&
	       get_unaligned_be32(data) == len && !get_unaligned_be32(data + 4) &&
	       !memcmp(data + 8, script, len);
}

static int do_ufsbootscr(struct cmd_tbl *cmdtp, int flag, int argc,
			 char *const argv[])
{
	struct udevice *ufs, *scsi;
	struct legacy_img_hdr *hdr;
	u32 selected;
	int ret;

	if (uclass_get_device(UCLASS_UFS, 0, &ufs) ||
	    ufs_get_boot_lun(ufs, &selected) || selected > 2) {
		puts("UFS: invalid or unreadable bBootLunEn\n");
		return CMD_RET_FAILURE;
	}

	printf("UFS: bBootLunEn=%u\n", selected);
	if (!selected)
		return run_command("run boot_ufs_esp", 0);

	device_find_first_child(ufs, &scsi);
	if (!scsi)
		return CMD_RET_FAILURE;

	hdr = memalign(ARCH_DMA_MINALIGN, UFS_SCRIPT_SIZE);
	if (!hdr)
		return CMD_RET_FAILURE;

	ret = read_boot_wlun(scsi, hdr);
	if (ret || !valid_boot_script(hdr, selected)) {
		printf("UFS: BootLU%u read or script verification failed (%d)\n",
		       selected - 1, ret);
		ret = CMD_RET_FAILURE;
	} else {
		printf("UFS: Boot W-LU 0xb0 verified BootLU%u\n", selected - 1);
		ret = cmd_source_script(map_to_sysmem(hdr), NULL, NULL);
	}
	free(hdr);
	return ret;
}

U_BOOT_CMD(ufsbootscr, 1, 0, do_ufsbootscr,
	   "Run the Apollo QVP boot script selected by UFS bBootLunEn", "");
