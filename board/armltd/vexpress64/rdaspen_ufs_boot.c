// SPDX-License-Identifier: GPL-2.0+
/* Authenticated Boot A/B payload staged before UFS device initialization. */
#include <dm.h>
#include <efi_loader.h>
#include <efi_variable.h>
#include <event.h>
#include <malloc.h>
#include <memalign.h>
#include <pe.h>
#include <scsi.h>
#include <ufs.h>
#include <asm/unaligned.h>
#include <linux/sizes.h>

#define BOOT_WLUN	0xb0
#define BOOT_LBA	16
#define BLOCK_SIZE	SZ_4K

static struct udevice *boot_dev;
static void *payload;
static size_t payload_size;

static int read_blocks(struct udevice *bus, u8 *buf, u32 lba, u16 blocks)
{
	struct scsi_cmd cmd = {
		.cmd = { SCSI_READ10 },
		.cmdlen = 10,
		.lun = BOOT_WLUN,
		.dma_dir = DMA_FROM_DEVICE,
		.datalen = blocks * BLOCK_SIZE,
		.pdata = buf,
	};
	int ret;

	put_unaligned_be32(lba, cmd.cmd + 2);
	put_unaligned_be16(blocks, cmd.cmd + 7);
	ret = scsi_exec(bus, &cmd);
	if (ret && cmd.status == S_CHECK_COND && cmd.sensedatalen >= 3 &&
	    (cmd.sense_buf[2] & 0xf) == SENSE_UNIT_ATTENTION)
		ret = scsi_exec(bus, &cmd);

	return ret;
}

/* The Authenticode certificate table is the last part of a signed PE file. */
static size_t signed_pe_size(u8 *header)
{
	IMAGE_DOS_HEADER *dos = (void *)header;
	IMAGE_NT_HEADERS64 *nt;
	IMAGE_DATA_DIRECTORY *cert;
	u32 offset = get_unaligned_le32(&dos->e_lfanew);
	u32 start, size;

	if (get_unaligned_le16(&dos->e_magic) != IMAGE_DOS_SIGNATURE ||
	    offset > BLOCK_SIZE - sizeof(*nt))
		return 0;

	nt = (void *)(header + offset);
	if (get_unaligned_le32(&nt->Signature) != IMAGE_NT_SIGNATURE ||
	    get_unaligned_le16(&nt->FileHeader.Machine) != IMAGE_FILE_MACHINE_ARM64 ||
	    get_unaligned_le16(&nt->OptionalHeader.Magic) != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
	    get_unaligned_le32(&nt->OptionalHeader.NumberOfRvaAndSizes) <= IMAGE_DIRECTORY_ENTRY_SECURITY)
		return 0;

	cert = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_SECURITY];
	start = get_unaligned_le32(&cert->VirtualAddress);
	size = get_unaligned_le32(&cert->Size);
	if (start < offset + sizeof(*nt) || !size ||
	    start > SZ_1M || size > SZ_1M - start)
		return 0;

	return start + size;
}

void board_ufs_boot_read(struct udevice *ufs, struct udevice *scsi)
{
	ALLOC_CACHE_ALIGN_BUFFER(u8, header, BLOCK_SIZE);
	size_t size, blocks;

	if (!device_is_compatible(ufs, "qemu,ufs-hci"))
		return;
	boot_dev = ufs;
	free(payload);
	payload = NULL;
	if (read_blocks(scsi, header, BOOT_LBA, 1))
		return;
	size = signed_pe_size(header);
	if (!size)
		return;

	blocks = DIV_ROUND_UP(size, BLOCK_SIZE);
	payload = memalign(ARCH_DMA_MINALIGN, blocks * BLOCK_SIZE);
	if (!payload)
		return;
	memcpy(payload, header, BLOCK_SIZE);
	if (blocks > 1 && read_blocks(scsi, payload + BLOCK_SIZE, BOOT_LBA + 1,
				      blocks - 1)) {
		free(payload);
		payload = NULL;
		return;
	}
	payload_size = size;
	printf("UFS Boot W-LU pre-fDeviceInit READ: %zu bytes\n", size);
}

#define DECLARE_AUTH(name) extern const u8 rdaspen_##name[], rdaspen_##name##_end[]
DECLARE_AUTH(db);
DECLARE_AUTH(dbx);
DECLARE_AUTH(kek);
DECLARE_AUTH(pk);

static efi_status_t enroll_boot_keys(void)
{
	static const struct {
		const u16 *name;
		const u8 *data, *end;
	} keys[] = {
		{ u"db", rdaspen_db, rdaspen_db_end },
		{ u"dbx", rdaspen_dbx, rdaspen_dbx_end },
		{ u"KEK", rdaspen_kek, rdaspen_kek_end },
		{ u"PK", rdaspen_pk, rdaspen_pk_end },
	};
	efi_status_t ret;
	u8 setup_mode;
	efi_uintn_t size = sizeof(setup_mode);

	if (efi_secure_boot_enabled())
		return EFI_SUCCESS;
	ret = efi_get_variable_int(u"SetupMode", &efi_global_variable_guid, NULL,
				   &size, &setup_mode, NULL);
	if (ret != EFI_SUCCESS || size != 1 || setup_mode != 1)
		return EFI_SECURITY_VIOLATION;

	for (int i = 0; i < ARRAY_SIZE(keys); i++) {
		ret = efi_set_variable_int(keys[i].name,
					   efi_auth_var_get_guid(keys[i].name),
					   EFI_VARIABLE_NON_VOLATILE |
					   EFI_VARIABLE_BOOTSERVICE_ACCESS |
					   EFI_VARIABLE_RUNTIME_ACCESS |
					   EFI_VARIABLE_TIME_BASED_AUTHENTICATED_WRITE_ACCESS,
					   keys[i].end - keys[i].data,
					   keys[i].data, true);
		if (ret != EFI_SUCCESS) {
			printf("UFS Boot LU: could not enroll %ls (%lx)\n",
			       keys[i].name, ret);
			return ret;
		}
	}
	return efi_secure_boot_enabled() ? EFI_SUCCESS : EFI_SECURITY_VIOLATION;
}

static int rdaspen_run_boot_lu(void)
{
	struct udevice *dev;
	efi_handle_t handle;
	efi_status_t ret;
	u32 selected;

	if (uclass_first_device_err(UCLASS_UFS, &dev) || boot_dev != dev ||
	    ufs_get_boot_lun(dev, &selected))
		panic("UFS Boot LU selection unavailable");
	if (!selected)
		return 0;
	if (selected > 2 || !payload)
		panic("UFS Boot LU %u: invalid or truncated EFI payload", selected);
	ret = efi_init_obj_list();
	if (ret == EFI_SUCCESS)
		ret = enroll_boot_keys();
	if (ret != EFI_SUCCESS)
		panic("UFS Boot LU: Secure Boot unavailable (%lx)", ret);
	ret = EFI_CALL(efi_load_image(false, efi_root, NULL, payload,
				      payload_size, &handle));
	if (ret != EFI_SUCCESS)
		panic("UFS Boot LU %u: EFI authentication/load failed (%lx)", selected, ret);

	printf("UFS Boot LU %c: EFI authenticated, starting image\n", 'A' + selected - 1);
	ret = EFI_CALL(efi_start_image(handle, NULL, NULL));
	if (ret != EFI_SUCCESS)
		panic("UFS Boot LU %u: EFI execution failed (%lx)", selected, ret);
	free(payload);
	payload = NULL;
	return 0;
}
EVENT_SPY_SIMPLE(EVT_MAIN_LOOP, rdaspen_run_boot_lu);
