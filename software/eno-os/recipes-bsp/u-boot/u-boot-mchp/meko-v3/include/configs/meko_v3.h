/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Configuration file for the Meko V3 handheld.
 */

#ifndef __CONFIG_H
#define __CONFIG_H

#define CFG_SYS_AT91_SLOW_CLOCK		32768
#define CFG_SYS_AT91_MAIN_CLOCK		24000000	/* 24 MHz crystal */

/* 512 MiB DDR3L (one MT41K256M16TW) */
#define CFG_SYS_SDRAM_BASE		0x60000000
#define CFG_SYS_SDRAM_SIZE		0x20000000

#endif
