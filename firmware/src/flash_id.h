/* SPDX-License-Identifier: GPL-3.0-only */
/* The SPI NOR parts an FM-1 carries: the Puya P25Q80 (0x856014) and, on newer units, the UC25HQ80 (0xB36014).
 * Both are 1 MiB and take the generic commands fm1_flash.h uses (9F, 05/35, 06, 20, 02, 0B). After Dinghy
 * f77bf03 (zvenson). Without the second ID such a unit saves nothing and refuses the updater and the rescue. */
#ifndef FLASH_ID_H
#define FLASH_ID_H
#define FL_JEDEC_OK(id) ((id) == 0x856014u || (id) == 0xB36014u)
#endif
