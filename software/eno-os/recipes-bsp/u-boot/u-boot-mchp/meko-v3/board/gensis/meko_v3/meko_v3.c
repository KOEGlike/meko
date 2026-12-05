// SPDX-License-Identifier: GPL-2.0+
/*
 * Board code for the Meko V3 handheld (Microchip SAMA7D65).
 */

#include <debug_uart.h>
#include <init.h>
#include <fdtdec.h>
#include <asm/global_data.h>
#include <asm/arch/at91_common.h>
#include <asm/arch/atmel_pio4.h>
#include <asm/arch/clk.h>
#include <asm/arch/sama7d65.h>

DECLARE_GLOBAL_DATA_PTR;

#if IS_ENABLED(CONFIG_DEBUG_UART_BOARD_INIT)
/* Early console before the device tree is parsed: FLEXCOM6 on PD18 (TX) / PD19 (RX) */
void board_debug_uart_init(void)
{
	atmel_pio4_set_b_periph(AT91_PIO_PORTD, 18, 0);
	atmel_pio4_set_b_periph(AT91_PIO_PORTD, 19, 0);
	at91_periph_clk_enable(ATMEL_ID_FLEXCOM6);
}
#endif

int board_init(void)
{
	/* where the kernel finds its boot parameters */
	gd->bd->bi_boot_params = gd->bd->bi_dram[0].start + 0x100;
	return 0;
}

/* RAM size and location come from the memory node in the device tree */
int dram_init(void)
{
	return fdtdec_setup_mem_size_base();
}

int dram_init_banksize(void)
{
	return fdtdec_setup_memory_banksize();
}
