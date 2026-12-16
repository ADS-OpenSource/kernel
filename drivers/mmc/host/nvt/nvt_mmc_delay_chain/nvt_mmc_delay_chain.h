#ifndef _SDIO_DELAY_CHAIN_H
#define _SDIO_DELAY_CHAIN_H

#include "nvt_mmchost.h"
#include <linux/types.h>
#include <linux/uaccess.h>
#include <plat/pad.h>
#include <plat/top.h>

#define NVT_MMC_HOST_MAX 3
#define NVT_MMC_DELAY_CLOCK_SETTING_MAX 4

enum nvt_mmc_delay_clock {
    NVT_MMC_DELAY_CLOCK_96M = 96000000U,
    NVT_MMC_DELAY_CLOCK_MAX = 192000000U,
    ENUM_DUMMY4WORD(NVT_MMC_DELAY_CLOCK)
};

enum nvt_mmc_delay_chain_type {
    NVT_MMC_DELAY_CHAIN_INVALID,
    NVT_MMC_DELAY_CHAIN_DLL,
    NVT_MMC_DELAY_CHAIN_AUTO_PHASE,
    NVT_MMC_DELAY_CHAIN_MANUAL_INDLY,
    ENUM_DUMMY4WORD(NVT_MMC_DELAY_CHAIN_TYPE)
};

struct nvt_mmc_delay_clock_setting {
	u32 max_clock;
	u32 unit;
	u32 data_phase;
};

struct nvt_mmc_host_delay_cfg {
    enum nvt_mmc_delay_chain_type chain_type;
    u32 cmd_phase;
    u32 data_dll;
    u32 cmd_dll;
    u32 clock_setting_num;
    struct nvt_mmc_delay_clock_setting clock_settings[NVT_MMC_DELAY_CLOCK_SETTING_MAX];
};

extern enum nvt_mmc_delay_chain_type host_delay_chain_type[NVT_MMC_HOST_MAX];
extern bool use_indly[NVT_MMC_HOST_MAX];

/* golden_unit is referenced only by nvt_mmc_test.c. */
extern u32 golden_unit[NVT_MMC_HOST_MAX];

extern void nvt_mmc_chain_type(u32 host_id, u32 max_frequency);
extern int nvt_mmc_auto_tuning_with_dLL(struct mmc_host *mmc, u32 opcode);
extern int nvt_mmc_auto_tuning_phase_unit(struct mmc_host *mmc, u32 opcode);
extern int nvt_mmc_auto_tuning_manual_indly(struct mmc_host *mmc, u32 opcode);
extern void nvt_mmc_hs400_complete_with_dLL(struct mmc_host *mmc);
extern void nvt_mmc_hs400_complete_phase_unit(struct mmc_host *mmc);

typedef enum {
	SDIO_PHASE_TYPE_CMD,
	SDIO_PHASE_TYPE_DATA,
	ENUM_DUMMY4WORD(SDIO_PHASE_TYPE)
} SDIO_PHASE_TYPE;

#endif
