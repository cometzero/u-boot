// SPDX-License-Identifier: GPL-2.0+
#include <efi_api.h>

efi_status_t EFIAPI efi_main(efi_handle_t handle, struct efi_system_table *table)
{
#ifdef BOOT_SLOT_A
	return table->con_out->output_string(table->con_out, u"ZENA_BOOT_LU_EXEC=A\r\n");
#else
	return table->con_out->output_string(table->con_out, u"ZENA_BOOT_LU_EXEC=B\r\n");
#endif
}
