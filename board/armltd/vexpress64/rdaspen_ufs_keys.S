/* SPDX-License-Identifier: GPL-2.0+ */
.section .rodata.rdaspen_ufs_keys,"a"
.macro key name, file
.balign 8
.global rdaspen_\name
rdaspen_\name:
.incbin "\file"
.global rdaspen_\()\name\()_end
rdaspen_\()\name\()_end:
.endm

key pk, ufs-boot-auth/PK.auth
key kek, ufs-boot-auth/KEK.auth
key db, ufs-boot-auth/DB.auth
key dbx, ufs-boot-auth/DBX.auth
