# SPDX-License-Identifier: GPL-2.0+
#
# (C) Copyright 2000-2004
# Wolfgang Denk, DENX Software Engineering, wd@denx.de.

obj-y	:= vexpress64.o

ifeq ($(CONFIG_BLOBLIST_PASSAGE_MANDATORY),)
obj-$(CONFIG_OF_HAS_PRIOR_STAGE)	+= lowlevel_init.o
endif

obj-$(CONFIG_TARGET_VEXPRESS64_JUNO)	+= pcie.o

ifeq ($(RD_ASPEN_VARIANT),cfg2)
ccflags-y += -DRD_ASPEN_VARIANT_CFG2
obj-$(CONFIG_FWU_ARM_PSA) += rdaspen_fw_images.o
endif

obj-$(CONFIG_RDASPEN_UFS_BOOT) += rdaspen_ufs_boot.o rdaspen_ufs_keys.o
$(obj)/rdaspen_ufs_keys.o: $(addprefix $(objtree)/ufs-boot-auth/,PK.auth KEK.auth DB.auth DBX.auth)
