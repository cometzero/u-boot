// SPDX-License-Identifier: GPL-2.0+
/**
 * ufs.c - UFS specific U-Boot commands
 *
 * Copyright (C) 2019 Texas Instruments Incorporated - https://www.ti.com
 *
 */
#include <command.h>
#include <dm.h>
#include <mapmem.h>
#include <ufs.h>
#include <vsprintf.h>
#include <linux/string.h>

static int do_provision(int argc, char *const argv[])
{
	static const char *const actions[] = {
		[UFS_CHECK] = "check", [UFS_APPLY] = "apply",
		[UFS_VERIFY] = "verify", [UFS_SELECT_A] = "select-a",
		[UFS_SELECT_B] = "select-b",
	};
	struct udevice *dev;
	ulong addr, len;
	const u8 *plan;
	int action, ret;

	if (uclass_get_device(UCLASS_UFS, 0, &dev))
		return CMD_RET_FAILURE;
	if (argc == 2 && !strcmp(argv[1], "info"))
		return ufs_provision(dev, UFS_INFO, NULL) ? CMD_RET_FAILURE : 0;
	if (argc != 5 || strcmp(argv[1], "provision") ||
	    strict_strtoul(argv[3], 16, &addr) ||
	    strict_strtoul(argv[4], 16, &len) || len != UFS_PLAN_SIZE)
		return CMD_RET_USAGE;
	for (action = UFS_CHECK; action < ARRAY_SIZE(actions); action++)
		if (!strcmp(argv[2], actions[action]))
			break;
	if (action == ARRAY_SIZE(actions))
		return CMD_RET_USAGE;
	plan = map_sysmem(addr, len);
	ret = ufs_provision(dev, action, plan);
	unmap_sysmem(plan);
	if (ret)
		printf("UFS provision %s failed (%d)\n", argv[2], ret);
	else
		printf("UFS provision %s OK\n", argv[2]);
	return ret ? CMD_RET_FAILURE : 0;
}

static int do_ufs(struct cmd_tbl *cmdtp, int flag, int argc, char *const argv[])
{
	int dev, ret;

	if (IS_ENABLED(CONFIG_CMD_UFS_PROVISION) && argc >= 2 &&
	    (!strcmp(argv[1], "info") || !strcmp(argv[1], "provision")))
		return do_provision(argc, argv);
	if (argc >= 2 && argc <= 3) {
		if (!strcmp(argv[1], "init")) {
			if (argc == 3) {
				dev = dectoul(argv[2], NULL);
				ret = ufs_probe_dev(dev);
				if (ret)
					return CMD_RET_FAILURE;
			} else {
				ufs_probe();
			}

			return CMD_RET_SUCCESS;
		}
	}

	return CMD_RET_USAGE;
}

U_BOOT_CMD(ufs, 5, !IS_ENABLED(CONFIG_CMD_UFS_PROVISION), do_ufs,
	   "UFS sub-system",
	   "init [dev] - init UFS subsystem\n"
#ifdef CONFIG_CMD_UFS_PROVISION
	   "ufs info - list geometry, lock and LUs\n"
	   "ufs provision check|apply|verify|select-a|select-b addr size - AUF1 plan\n"
#endif
);
