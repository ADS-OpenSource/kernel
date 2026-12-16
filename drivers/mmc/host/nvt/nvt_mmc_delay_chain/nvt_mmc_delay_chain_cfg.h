#ifndef _SDIO_DELAY_CHAIN_CFG_H
#define _SDIO_DELAY_CHAIN_CFG_H

#define NVT_MMC_ARRAY_SIZE(_array) (sizeof(_array) / sizeof((_array)[0]))

static const struct nvt_mmc_host_delay_cfg *nvt_mmc_get_platform_delay_cfg(u32 *cfg_num)
{
#if defined(CONFIG_NVT_IVOT_PLAT_NS02401)
	static const struct nvt_mmc_host_delay_cfg cfg[] = {
		{
			.chain_type = NVT_MMC_DELAY_CHAIN_MANUAL_INDLY,
			.cmd_phase = 0,
			.data_dll = 0,
			.cmd_dll = 0,
			.clock_setting_num = 1,
			.clock_settings = {
				{
					.max_clock = NVT_MMC_DELAY_CLOCK_96M,
					.unit = 0,
					.data_phase = 0,
				},
			},
		},
		{
			.chain_type = NVT_MMC_DELAY_CHAIN_DLL,
			.cmd_phase = 3,
			.data_dll = 0x29,
			.cmd_dll = 0x2C,
			.clock_setting_num = 2,
			.clock_settings = {
				{
					.max_clock = NVT_MMC_DELAY_CLOCK_96M,
					.unit = 0,
					.data_phase = 3,
				},
				{
					.max_clock = NVT_MMC_DELAY_CLOCK_MAX,
					.unit = 0,
					.data_phase = 3,
				},
			},
		},
	};
#elif defined(CONFIG_NVT_IVOT_PLAT_NS02301)
	static const struct nvt_mmc_host_delay_cfg cfg[] = {
		{
			.chain_type = NVT_MMC_DELAY_CHAIN_MANUAL_INDLY,
			.cmd_phase = 0,
			.data_dll = 0,
			.cmd_dll = 0,
			.clock_setting_num = 1,
			.clock_settings = {
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M, 
                    .unit = 0, 
                    .data_phase = 0 
                },
			},
		},
		{
			.chain_type = NVT_MMC_DELAY_CHAIN_MANUAL_INDLY,
			.cmd_phase = 0,
			.data_dll = 0,
			.cmd_dll = 0,
			.clock_setting_num = 1,
			.clock_settings = {
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M, 
                    .unit = 0, 
                    .data_phase = 0 
                },
			},
		},
		{
			.chain_type = NVT_MMC_DELAY_CHAIN_DLL,
			.cmd_phase = 3,
			.data_dll = 0x15,
			.cmd_dll = 0x2C,
			.clock_setting_num = 2,
			.clock_settings = {
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M, 
                    .unit = 0, 
                    .data_phase = 3 
                },
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_MAX, 
                    .unit = 0, 
                    .data_phase = 3 
                },
			},
		},
	};
#elif defined(CONFIG_NVT_IVOT_PLAT_NS02501)
	static const struct nvt_mmc_host_delay_cfg cfg[] = {
		{
			.chain_type = NVT_MMC_DELAY_CHAIN_MANUAL_INDLY,
			.cmd_phase = 0,
			.data_dll = 0,
			.cmd_dll = 0,
			.clock_setting_num = 1,
			.clock_settings = {
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M, 
                    .unit = 0, 
                    .data_phase = 0 
                },
			},
		},
		{
			.chain_type = NVT_MMC_DELAY_CHAIN_MANUAL_INDLY,
			.cmd_phase = 0,
			.data_dll = 0,
			.cmd_dll = 0,
			.clock_setting_num = 1,
			.clock_settings = {
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M, 
                    .unit = 0, 
                    .data_phase = 0 
                },
			},
		},
		{
			.chain_type = NVT_MMC_DELAY_CHAIN_DLL,
			.cmd_phase = 3,
			.data_dll = 0xA,
			.cmd_dll = 0x2C,
			.clock_setting_num = 2,
			.clock_settings = {
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M, 
                    .unit = 0, 
                    .data_phase = 2 
                },
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_MAX, 
                    .unit = 0, 
                    .data_phase = 2 
                },
			},
		},
	};
#elif defined(CONFIG_NVT_IVOT_PLAT_NS02302)
	static const struct nvt_mmc_host_delay_cfg cfg[] = {
		{
			.chain_type = NVT_MMC_DELAY_CHAIN_MANUAL_INDLY,
			.cmd_phase = 0,
			.data_dll = 0,
			.cmd_dll = 0,
			.clock_setting_num = 1,
			.clock_settings = {
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M, 
                    .unit = 0, 
                    .data_phase = 0 
                },
			},
		},
		{
			.chain_type = NVT_MMC_DELAY_CHAIN_MANUAL_INDLY,
			.cmd_phase = 0,
			.data_dll = 0,
			.cmd_dll = 0,
			.clock_setting_num = 1,
			.clock_settings = {
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M, 
                    .unit = 0, 
                    .data_phase = 0 
                },
			},
		},
		{
			.chain_type = NVT_MMC_DELAY_CHAIN_DLL,
			.cmd_phase = 3,
			.data_dll = 0x15,
			.cmd_dll = 0x2C,
			.clock_setting_num = 2,
			.clock_settings = {
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M, 
                    .unit = 0, 
                    .data_phase = 3 
                },
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_MAX, 
                    .unit = 0,
                    .data_phase = 3 
                },
			},
		},
	};
	static const struct nvt_mmc_host_delay_cfg ns02402_cfg[] = {
		{
			.chain_type = NVT_MMC_DELAY_CHAIN_DLL,
			.cmd_phase = 0,
			.data_dll = 0,
			.cmd_dll = 0,
			.clock_setting_num = 2,
			.clock_settings = {
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M, 
                    .unit = 0, 
                    .data_phase = 0 },
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_MAX, 
                    .unit = 0, 
                    .data_phase = 0 
                },
			},
		},
		{
			.chain_type = NVT_MMC_DELAY_CHAIN_DLL,
			.cmd_phase = 0,
			.data_dll = 0,
			.cmd_dll = 0,
			.clock_setting_num = 2,
			.clock_settings = {
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M, 
                    .unit = 0, 
                    .data_phase = 0 
                },
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_MAX, 
                    .unit = 0, 
                    .data_phase = 0 
                },
			},
		},
		{
			.chain_type = NVT_MMC_DELAY_CHAIN_DLL,
			.cmd_phase = 3,
			.data_dll = 0x15,
			.cmd_dll = 0x2C,
			.clock_setting_num = 2,
			.clock_settings = {
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M, 
                    .unit = 0, 
                    .data_phase = 3 
                },
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_MAX, 
                    .unit = 0, 
                    .data_phase = 3 
                },
			},
		},
	};

	if (nvt_get_chip_id() == CHIP_NS02402) {
		*cfg_num = NVT_MMC_ARRAY_SIZE(ns02402_cfg);
		return ns02402_cfg;
	}
#elif defined(CONFIG_NVT_IVOT_PLAT_NS02201)
	static const struct nvt_mmc_host_delay_cfg cfg[] = {
		{
			.chain_type = NVT_MMC_DELAY_CHAIN_AUTO_PHASE,
			.cmd_phase = 0,
			.data_dll = 0,
			.cmd_dll = 0,
			.clock_setting_num = 2,
			.clock_settings = {
				{
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M,
                    .unit = 0,
                    .data_phase = 0
                },
				{
                    .max_clock = NVT_MMC_DELAY_CLOCK_MAX,
                    .unit = 0,
                    .data_phase = 0
                },
			},
		},
		{
			.chain_type = NVT_MMC_DELAY_CHAIN_AUTO_PHASE,
			.cmd_phase = 0,
			.data_dll = 0,
			.cmd_dll = 0,
			.clock_setting_num = 2,
			.clock_settings = {
				{
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M,
                    .unit = 0,
                    .data_phase = 0
                },
				{
                    .max_clock = NVT_MMC_DELAY_CLOCK_MAX,
                    .unit = 0,
                    .data_phase = 0
                },
			},
		},
		{
			.chain_type = NVT_MMC_DELAY_CHAIN_AUTO_PHASE,
			.cmd_phase = 3,
			.data_dll = 0x15,
			.cmd_dll = 0x2C,
			.clock_setting_num = 2,
			.clock_settings = {
				{
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M,
                    .unit = 12,
                    .data_phase = 2
                },
				{
                    .max_clock = NVT_MMC_DELAY_CLOCK_MAX,
                    .unit = 9,
                    .data_phase = 1
                },
			},
		},
	};
#elif defined(CONFIG_NVT_IVOT_PLAT_NA51102)
	static const struct nvt_mmc_host_delay_cfg cfg[] = {
		{
			.chain_type = NVT_MMC_DELAY_CHAIN_AUTO_PHASE,
			.cmd_phase = 0,
			.data_dll = 0,
			.cmd_dll = 0,
			.clock_setting_num = 2,
			.clock_settings = {
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M, 
                    .unit = 0, 
                    .data_phase = 0 
                },
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_MAX, 
                    .unit = 0, 
                    .data_phase = 0 
                },
			},
		},
		{
			.chain_type = NVT_MMC_DELAY_CHAIN_AUTO_PHASE,
			.cmd_phase = 0,
			.data_dll = 0,
			.cmd_dll = 0,
			.clock_setting_num = 2,
			.clock_settings = {
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M, 
                    .unit = 0, 
                    .data_phase = 0 
                },
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_MAX, 
                    .unit = 0, 
                    .data_phase = 0 
                },
			},
		},
		{
			.chain_type = NVT_MMC_DELAY_CHAIN_AUTO_PHASE,
			.cmd_phase = 3,
			.data_dll = 0x15,
			.cmd_dll = 0x2C,
			.clock_setting_num = 2,
			.clock_settings = {
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M, 
                    .unit = 15, 
                    .data_phase = 2 
                },
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_MAX, 
                    .unit = 8, 
                    .data_phase = 2 
                },
			},
		},
	};
#elif defined(CONFIG_NVT_IVOT_PLAT_NA51090)
	static const struct nvt_mmc_host_delay_cfg cfg[] = {
		{
			.chain_type = NVT_MMC_DELAY_CHAIN_MANUAL_INDLY,
			.cmd_phase = 0,
			.data_dll = 0,
			.cmd_dll = 0,
			.clock_setting_num = 1,
			.clock_settings = {
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M, 
                    .unit = 0, 
                    .data_phase = 0 
                },
			},
		},
		{
			.chain_type = NVT_MMC_DELAY_CHAIN_MANUAL_INDLY,
			.cmd_phase = 0,
			.data_dll = 0x15,
			.cmd_dll = 0x2C,
			.clock_setting_num = 1,
			.clock_settings = {
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M, 
                    .unit = 0, 
                    .data_phase = 0 
                },
			},
		},
		{
			.chain_type = NVT_MMC_DELAY_CHAIN_AUTO_PHASE,
			.cmd_phase = 3,
			.data_dll = 0x15,
			.cmd_dll = 0x2C,
			.clock_setting_num = 2,
			.clock_settings = {
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M, 
                    .unit = 0, 
                    .data_phase = 5 
                },
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_MAX, 
                    .unit = 0, 
                    .data_phase = 5 
                },
			},
		},
	};

#elif defined(CONFIG_NVT_IVOT_PLAT_NS02502)
    static const struct nvt_mmc_host_delay_cfg cfg[] = {
        {
            .chain_type = NVT_MMC_DELAY_CHAIN_MANUAL_INDLY,
            .cmd_phase = 0,
            .data_dll = 0,
            .cmd_dll = 0,
            .clock_setting_num = 1,
            .clock_settings = {
                {
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M,
                    .unit = 0,
                    .data_phase = 0,
                },
            },
        },
        {
            .chain_type = NVT_MMC_DELAY_CHAIN_MANUAL_INDLY,
            .cmd_phase = 0,
            .data_dll = 0,
            .cmd_dll = 0,
            .clock_setting_num = 1,
            .clock_settings = {
                {
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M,
                    .unit = 0,
                    .data_phase = 0,
                },
            },
        },
        {
            .chain_type = NVT_MMC_DELAY_CHAIN_DLL,
            .cmd_phase = 2,
            .data_dll = 0x19,
            .cmd_dll = 0x19,
            .clock_setting_num = 2,
            .clock_settings = {
                {
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M,
                    .unit = 0,
                    .data_phase = 0,
                },
                {
                    .max_clock = NVT_MMC_DELAY_CLOCK_MAX,
                    .unit = 0,
                    .data_phase = 2,
                },
            },
        },
    };
#else
	static const struct nvt_mmc_host_delay_cfg cfg[] = {
		{
			.chain_type = NVT_MMC_DELAY_CHAIN_MANUAL_INDLY,
			.cmd_phase = 0,
			.data_dll = 0,
			.cmd_dll = 0,
			.clock_setting_num = 1,
			.clock_settings = {
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M, 
                    .unit = 0, 
                    .data_phase = 0 
                },
			},
		},
		{
			.chain_type = NVT_MMC_DELAY_CHAIN_MANUAL_INDLY,
			.cmd_phase = 0,
			.data_dll = 0,
			.cmd_dll = 0,
			.clock_setting_num = 1,
			.clock_settings = {
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M, 
                    .unit = 0, 
                    .data_phase = 0 
                },
			},
		},
		{
			.chain_type = NVT_MMC_DELAY_CHAIN_AUTO_PHASE,
			.cmd_phase = 3,
			.data_dll = 0x15,
			.cmd_dll = 0x2C,
			.clock_setting_num = 2,
			.clock_settings = {
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_96M, 
                    .unit = 0, 
                    .data_phase = 5 
                },
				{ 
                    .max_clock = NVT_MMC_DELAY_CLOCK_MAX, 
                    .unit = 0, 
                    .data_phase = 5 
                },
			},
		},
	};
#endif

	*cfg_num = NVT_MMC_ARRAY_SIZE(cfg);
	return cfg;
}

#endif
