/**
	GPIO header file
	This file will setup gpio related base address
	@file       nvt-gpio.h
	@ingroup
	@note
	Copyright   Novatek Microelectronics Corp. 2014.  All rights reserved.

	This program is free software; you can redistribute it and/or modify
	it under the terms of the GNU General Public License version 2 as
	published by the Free Software Foundation.
*/
#ifndef __ASM_ARCH_NA51102_NVT_GPIO_H
#define __ASM_ARCH_NA51102_NVT_GPIO_H

#include <linux/types.h>
#include <linux/irq.h>
#include "hardware.h"

#define NVT_GPIO_STG_DATA_0  0x00
#define NVT_GPIO_STG_DIR_0   0x30
#define NVT_GPIO_STG_SET_0   0x60
#define NVT_GPIO_STG_CLR_0   0x90
#define NVT_GPIO_STS_CPU     0xC0
#define NVT_GPIO_STS_CPU2    0xD8
#define NVT_GPIO_STS_CPU3    0xF0
#define NVT_GPIO_STS_CPU4    0x108
#define NVT_GPIO_INTEN_CPU   0x120
#define NVT_GPIO_INTEN_CPU2  0x138
#define NVT_GPIO_INTEN_CPU3  0x150
#define NVT_GPIO_INTEN_CPU4  0x168
#define NVT_GPIO_INT_TYPE    0x180
#define NVT_GPIO_INT_POL     0x198
#define NVT_GPIO_EDGE_TYPE   0x1B0
#define NVT_GPIO_TO_CPU      0x1C8

/* GPIO pin number translation  */
#define C_GPIO(pin)                  (pin)
#define L_GPIO(pin)                  (pin + 0x20)
#define P_GPIO(pin)                  (pin + 0x40)
#define HSI_GPIO(pin)                (pin + 0x80)
#define D_GPIO(pin)                  (pin + 0xA0)
#define S_GPIO(pin)                  (pin + 0xC0)
#define DSI_GPIO(pin)                (pin + 0xE0)
#define A_GPIO(pin)                  (pin + 0x100)

#define C_GPIO_NUM                   24
#define L_GPIO_NUM                   31
#define P_GPIO_NUM                   38
#define HSI_GPIO_NUM                 24
#define D_GPIO_NUM                   14
#define S_GPIO_NUM                   27
#define DSI_GPIO_NUM                 11
#define A_GPIO_NUM                   4

#define NVT_GPIO_INTEN_CPU_NUM       4
#define NVT_GPIO_CPU_REG_OFFSET      (NVT_GPIO_INTEN_CPU2 - NVT_GPIO_INTEN_CPU)

#define IRQ_SPI_START                32
#define IRQ_SPI_END                  256

#define NVT_GPIO_INT_EXT_TOTAL		173

#ifndef CONFIG_SPARSE_IRQ
#define NR_IRQS (288 + NVT_GPIO_INT_EXT_TOTAL)
#endif

#define NVT_IRQ_GPIO_EXT_START       (IRQ_SPI_END)

/* GPIO total pin number */
#define NVT_GPIO_NUMBER              (A_GPIO(A_GPIO_NUM))

#define GPIO_DATA_NUM           9
#define GPIO_IRQ_NUM            6
#define NR_GPIO_IRQ_GROP_NUM    32
#define GPIO_IRQ_TOTAL                  (GPIO_IRQ_NUM * NR_GPIO_IRQ_GROP_NUM)
#define GPIO_IRQ_CON_NUM        18

#endif /* __ASM_ARCH_NA51102_NVT_GPIO_H */
