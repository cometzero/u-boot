/* SPDX-License-Identifier: GPL-2.0+ */
#ifndef _UFS_H
#define _UFS_H

#include <linux/types.h>

struct udevice;

/**
 * ufs_probe() - initialize all devices in the UFS uclass
 *
 * Return: 0 if Ok, -ve on error
 */
int ufs_probe(void);

/**
 * ufs_probe_dev() - initialize a particular device in the UFS uclass
 *
 * @index: index in the uclass sequence
 *
 * Return: 0 if successfully probed, -ve on error
 */
int ufs_probe_dev(int index);

/* Read bBootLunEn (0 = disabled, 1 = Boot A, 2 = Boot B). */
int ufs_get_boot_lun(struct udevice *ufs, u32 *selected);

enum ufs_plan_action {
	UFS_INFO,
	UFS_CHECK,
	UFS_APPLY,
	UFS_VERIFY,
	UFS_SELECT_A,
	UFS_SELECT_B,
};

#define UFS_PLAN_SIZE 28

/* AUF1, big-endian allocation unit bytes, four LU counts and CRC32. */
int ufs_provision(struct udevice *ufs, enum ufs_plan_action action,
		  const u8 *plan);

#endif
