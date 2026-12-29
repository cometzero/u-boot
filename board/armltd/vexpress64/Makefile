# SPDX-License-Identifier: GPL-2.0+
#
# (C) Copyright 2000-2004
# Wolfgang Denk, DENX Software Engineering, wd@denx.de.

obj-y	:= vexpress64.o

obj-$(CONFIG_OF_HAS_PRIOR_STAGE)	+= lowlevel_init.o

obj-$(CONFIG_TARGET_VEXPRESS64_JUNO)	+= pcie.o

ifeq ($(CONFIG_TARGET_APOLLO_FVP),y)
obj-$(CONFIG_EFI_HAVE_CAPSULE_SUPPORT)	+= apollo_fvp_fw_images.o
else ifeq ($(CONFIG_TARGET_APOLLO_QVP),y)
obj-$(CONFIG_UFS_QEMU)	+= apollo_qvp_ufs.o
obj-$(CONFIG_EFI_HAVE_CAPSULE_SUPPORT)	+= apollo_qvp_fw_images.o
else
ifeq ($(RD_ASPEN_VARIANT),cfg2)
ccflags-y += -DRD_ASPEN_VARIANT_CFG2
endif

ifeq ($(RD_ASPEN_VARIANT),rtl)
ifeq ($(RD_ASPEN_RTL_VARIANT),fpga)
ccflags-y += -DRD_ASPEN_RTL_FPGA
endif
endif

obj-$(CONFIG_EFI_HAVE_CAPSULE_SUPPORT)	+= rdaspen_fw_images.o
endif
