/**
    NVT clock external api header file
    This file will provide NVT clock external API
    @file       nvt-clk-ext.h
    @ingroup
    @note
    Copyright   Novatek Microelectronics Corp. 2023.  All rights reserved.

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 2 as
    published by the Free Software Foundation.
*/
#ifndef __NVT_CLK_EXT_H__
#define __NVT_CLK_EXT_H__
int nvt_mux_clk_reset(struct clk *clock, bool reset);

#endif
