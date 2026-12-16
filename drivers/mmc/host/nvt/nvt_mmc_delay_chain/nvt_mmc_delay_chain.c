

#include "nvt_mmc_delay_chain.h"
#include "nvt_mmc_delay_chain_cfg.h"

static unsigned int debug_delay_chain_on = 0;
module_param_named(debug_delay_chain_on, debug_delay_chain_on, uint, 0600);

static unsigned int scan_indly_engineering_mode = 0;
module_param_named(scan_indly_engineering_mode, scan_indly_engineering_mode, uint, 0600);

#define SDIO_CHAIN(fmt, ...) do { \
		if (debug_delay_chain_on && host) \
			dev_info(mmc_dev(host->mmc), fmt, ##__VA_ARGS__); \
} while (0)

#define SDIO_SCAN_INDLY(fmt, ...) do { \
	if (scan_indly_engineering_mode && host) \
		dev_info(mmc_dev(host->mmc), fmt, ##__VA_ARGS__); \
} while (0)

#define NVT_TUNING_TIMEOUT 150

enum {
    INDLY_NUM = 128,
};

/* golden_unit is referenced only by nvt_mmc_test.c. */
u32 golden_unit[NVT_MMC_HOST_MAX];
bool use_indly[NVT_MMC_HOST_MAX];

static const struct nvt_mmc_host_delay_cfg *nvt_mmc_delay_cfg;
static u32 nvt_mmc_delay_cfg_num;

int nvt_mmc_tuning_with_indly(struct mmc_host *mmc, u32 opcode, u32 *tuned_indly);
void nvt_mmc_check_edge(struct mmc_nvt_host *host, u32 edge_result, u32 sample_clk_edge, u32 *zeropos, u32 *zerolength, SDIO_PHASE_TYPE type);
void nvt_mmc_check_edge_dll(struct mmc_nvt_host *host, u32 edge_result, u32 sample_clk_edge, u32 *zeropos, u32 *zerolength, SDIO_PHASE_TYPE type);

static const struct nvt_mmc_delay_clock_setting *nvt_mmc_get_delay_setting_by_id(u32 id, u32 current_clock)
{
	const struct nvt_mmc_host_delay_cfg *cfg;
	const struct nvt_mmc_delay_clock_setting *setting;
    const struct nvt_mmc_delay_clock_setting *last_setting;
	u32 setting_num, i;

	if (!nvt_mmc_delay_cfg || id >= nvt_mmc_delay_cfg_num) {
		return NULL;
	}

	cfg = &nvt_mmc_delay_cfg[id];
	if (!cfg->clock_setting_num) {
		return NULL;
	}

	
    setting_num = cfg->clock_setting_num;
    if (setting_num > NVT_MMC_DELAY_CLOCK_SETTING_MAX) {
        setting_num = NVT_MMC_DELAY_CLOCK_SETTING_MAX;
    }

    for (i = 0; i < setting_num; i++) {
        setting = &cfg->clock_settings[i];
        if (current_clock <= setting->max_clock) {
            return setting;
        }
    }

    last_setting = &cfg->clock_settings[setting_num - 1];
    pr_warn_ratelimited("mmc delay cfg: host%u current_clock(%u) exceeds max_clock(%u), use last setting unit(%u) data_phase(%u)\n",
        id, current_clock, last_setting->max_clock, last_setting->unit, last_setting->data_phase);

    return last_setting;
}

static const struct nvt_mmc_delay_clock_setting *nvt_mmc_get_delay_setting(struct mmc_nvt_host *host, u32 clock)
{
	return nvt_mmc_get_delay_setting_by_id(host->id, clock);
}

static void nvt_mmc_set_delay_cfg(const struct nvt_mmc_host_delay_cfg *cfg, u32 cfg_num, u32 host_id, u32 max_frequency)
{
    const struct nvt_mmc_delay_clock_setting *setting;

    nvt_mmc_delay_cfg = cfg;
    nvt_mmc_delay_cfg_num = cfg_num;

    if (!cfg || host_id >= NVT_MMC_HOST_MAX || host_id >= cfg_num) {
        return;
    }

    host_delay_chain_type[host_id] = cfg[host_id].chain_type;
    use_indly[host_id] = (cfg[host_id].chain_type == NVT_MMC_DELAY_CHAIN_MANUAL_INDLY);
    golden_unit[host_id] = 0;

    if (cfg[host_id].chain_type != NVT_MMC_DELAY_CHAIN_AUTO_PHASE) {
        return;
    }

    setting = nvt_mmc_get_delay_setting_by_id(host_id, max_frequency);
    if (setting) {
        golden_unit[host_id] = setting->unit;
    }
}

void nvt_mmc_chain_type(u32 host_id, u32 max_frequency)
{
    u32 cfg_num;
    nvt_mmc_set_delay_cfg(nvt_mmc_get_platform_delay_cfg(&cfg_num), cfg_num, host_id, max_frequency);
}

int nvt_mmc_tuning_with_indly(struct mmc_host *mmc, u32 opcode, u32 *tuned_indly)
{
	int result;
	int indly_result[INDLY_NUM] = {0};
	int indly_step;
	BOOL find_flag = FALSE;
    struct mmc_nvt_host *host = mmc_priv(mmc);
	u32 max_len = 0, tmp_max_len = 0;
	u32 start_idx = 0, tmp_start_idx = 0;
    u32 final_indly;

    if (!tuned_indly) {
        return -EINVAL;
    }
    *tuned_indly = 0;

	sdiohost_set_detdata(host, (mmc->ios.bus_width == MMC_BUS_WIDTH_4));
	sdiohost_setphyrst(host);

	/* TODO: add loop to zoom in phase_unit (according to ios.clock) to see the edges */
	for (indly_step = 0; indly_step < INDLY_NUM; indly_step++) {
		sdiohost_set_detclr(host);
		sdiohost_setphyindly(host, indly_step, indly_step);
		sdiohost_setphyrst(host);

		// receive cmd_rsp/data will trigger cmd/data edge detect respectively
		indly_result[indly_step] = mmc_send_tuning(mmc, opcode, NULL);
		SDIO_SCAN_INDLY("indly = %d, result = %d\n", indly_step, indly_result[indly_step]);
	}

	for (indly_step = 0; indly_step < INDLY_NUM; indly_step++) {
		if (indly_result[indly_step] == 0) {
			if (!find_flag) {
				find_flag = TRUE;
				tmp_max_len = 0;
				tmp_start_idx = indly_step;
			}

			tmp_max_len++;
			if (tmp_max_len > max_len) {
				max_len = tmp_max_len;
				start_idx = tmp_start_idx;
			}
		} else {
			find_flag = FALSE;
		}
	}

    final_indly = start_idx + (max_len / 2);
    SDIO_SCAN_INDLY("select indly = %3d  (start_idx = %d, max_len = %d)\n", final_indly, start_idx, max_len);
    sdiohost_setphyindly(host, final_indly, final_indly);
    sdiohost_setphyrst(host);

    result = mmc_send_tuning(mmc, opcode, NULL);
    if (result) {
        pr_err("SDIO%d Auto Tuning Cmd Fail, indly = %3d\r\n", host->id, final_indly);
        return -EIO;
    }

    *tuned_indly = final_indly;

    return E_OK;

}

void nvt_mmc_check_edge(struct mmc_nvt_host *host, u32 edge_result, u32 sample_clk_edge, u32 *zeropos, u32 *zerolength, SDIO_PHASE_TYPE type)
{
	u32 max_length = 0;
	u32 max_pos = 0;
	u32 best_pos = 0;
	u32 this_length = 0;
	u32 this_pos = 0;
	u32 pos;
	int i = 0;

	if (sample_clk_edge == SDIO_HOST_SAMPLE_CLK_EDGE_NEG) {
		edge_result = (edge_result >> SDIO_EDGE_RESULT_LEN);
	} else if (sample_clk_edge == SDIO_HOST_SAMPLE_CLK_EDGE_BOTH) {
		edge_result |= (edge_result >> SDIO_EDGE_RESULT_LEN);
	}

	for (i = 0; i < 2; i++){
		for (pos = 0; pos < SDIO_DELAY_PHASE_SEL_MAX; pos++) {
			if ((edge_result & (1 << pos)) == 0) {
				if (this_length == 0) {
					this_pos = pos + (SDIO_DELAY_PHASE_SEL_MAX * i);
				}
				this_length++;
			} else {
				if (this_length > max_length) {
					max_length = this_length;
					max_pos = this_pos;
				}
				SDIO_CHAIN("%s [i(%d) pos(%d)] [this_length(%d) this_pos(%d)]\n", (type == SDIO_PHASE_TYPE_CMD) ? "CMD" : "DAT", i, pos, this_length, this_pos);
				this_length = 0;
			}
		}
	}

	if ((max_length == 0) || (this_length > max_length)) {
		max_pos = this_pos;
		max_length = this_length;
	}

	// move BestPos to the center of zero bit
	if (max_length) {
		best_pos = max_pos + (max_length >> 1);
		if (best_pos >= SDIO_DELAY_PHASE_SEL_MAX) {
			best_pos = best_pos - SDIO_DELAY_PHASE_SEL_MAX;
		}
	}

	*zeropos = best_pos;
	*zerolength = max_length;

	SDIO_CHAIN("%s [sample_clk_edge(%d) edge_result(0x%04x)] [max_length(%d) max_pos(%d) best_pos(%d)]\n", (type == SDIO_PHASE_TYPE_CMD) ? "CMD" : "DAT", sample_clk_edge, edge_result, max_length, max_pos, best_pos);
}

void nvt_mmc_check_edge_dll(struct mmc_nvt_host *host, u32 edge_result, u32 sample_clk_edge, u32 *zeropos, u32 *zerolength, SDIO_PHASE_TYPE type)
{
	u32 max_length = 0;
	u32 max_pos = 0;
	u32 best_pos = 0;
	u32 this_length = 0;
	u32 this_pos = 0;
	u32 pos;
	int i = 0;

	if (sample_clk_edge == SDIO_HOST_SAMPLE_CLK_EDGE_NEG) {
		edge_result = (edge_result >> SDIO_EDGE_RESULT_LEN);
	} else if (sample_clk_edge == SDIO_HOST_SAMPLE_CLK_EDGE_BOTH) {
		edge_result |= (edge_result >> SDIO_EDGE_RESULT_LEN);
	}

	for (i = 0; i < 2; i++){
		for (pos = 0; pos < SDIO_DELAY_PHASE_SEL_MAX; pos++) {
			if ((edge_result & (1 << pos)) == 0) {
				if (this_length == 0) {
					this_pos = pos + (SDIO_DELAY_PHASE_SEL_MAX * i);
				}
				this_length++;
			} else {
				if (this_length >= max_length) {
					max_length = this_length;
					max_pos = this_pos;
				}
				SDIO_CHAIN("%s [i(%d) pos(%d)] [this_length(%d) this_pos(%d)]\n", (type == SDIO_PHASE_TYPE_CMD) ? "CMD" : "DAT", i, pos, this_length, this_pos);
				this_length = 0;
			}
		}
	}

	if ((max_length == 0) || (this_length > max_length)) {
		max_pos = this_pos;
		max_length = this_length;
	}

	// move BestPos to the center of zero bit
	if (max_length) {
		best_pos = max_pos + (max_length >> 1);
		if (best_pos >= SDIO_DELAY_PHASE_SEL_MAX) {
			best_pos = best_pos - SDIO_DELAY_PHASE_SEL_MAX;
		}
	}

	*zeropos = best_pos;
	*zerolength = max_length;

	SDIO_CHAIN("%s [sample_clk_edge(%d) edge_result(0x%04x)] [max_length(%d) max_pos(%d) best_pos(%d)]\n", (type == SDIO_PHASE_TYPE_CMD) ? "CMD" : "DAT", sample_clk_edge, edge_result, max_length, max_pos, best_pos);
}

int nvt_mmc_auto_tuning_with_dLL(struct mmc_host *mmc, u32 opcode)
{
	struct mmc_nvt_host *host = mmc_priv(mmc);
	SDIO_HOST_SAMPLE_CLK_EDGE sample_clk_edge;
	u32 det_cmd_out, det_data_out;
	u32 cmd_phase_sel = 0, data_phase_sel = 0;
	u32 sum_dll_cmd = 0, sum_dll_data = 0;
	u32 tuning_repeat;
	u32 cmd_zero_len, data_zero_len;
	u32 ret;
	unsigned long timeout;

	// use customer setting
	if ((mmc->ios.clock <= 48000000) ||
		(host->need_tuning == false)) {
		SDIO_CHAIN("bypass tuning, timing(%d) clock(%d) need_tuning(%d)\n", mmc->ios.timing, mmc->ios.clock, host->need_tuning);
		return E_OK;
	}

	// use HS200 paremeter to set HS400 setting
	// do not need to setting here, set at complete
	if (mmc->ios.timing == MMC_TIMING_MMC_HS400) {
		SDIO_CHAIN("bypass tuning, HS400\n");
		return E_OK;
	}

	// initial
	mmc->retune_period = 0;
	sdiohost_set_detmode(host, SDIO_HOST_DET_MODE_AUTO);
	sdiohost_set_detdata(host, (mmc->ios.bus_width == MMC_BUS_WIDTH_8));

	// hs200 tuning
	sample_clk_edge = host->neg_sample_edge;
	det_cmd_out = 0;
	det_data_out = 0;

	// dll clock must faster than 100M
	if (mmc->ios.clock > 100000000) {
		timeout = jiffies + msecs_to_jiffies(NVT_TUNING_TIMEOUT);
		// tuning dll
		for (tuning_repeat = 0; tuning_repeat < 3;) {
			/* Receive cmd_rsp/data will trigger cmd/data edge detect respectively.
			 * Only after seeing the DLL output three times, compute the average.
			 */
			sdiohost_set_dlldetclr(host, 0);
			sdiohost_setphyrst(host);
			mmc_send_tuning(mmc, opcode, NULL);

			ret = sdiohost_get_dllresult(host, &cmd_phase_sel, &data_phase_sel);

			if (time_after(jiffies, timeout)) {
				SDIO_CHAIN("tuning timeout\n");
				// If one or more tunings succeed, use the mean of the successful results.
				if (tuning_repeat < 1){
					return -EIO;
				} else {
					break;
				}
			}
			if (ret == (-ETIMEDOUT)) {
				// If the DLL times out, run tuning again.
				SDIO_CHAIN("DLL timeout\n");
				continue;

			} else if (ret) {
				SDIO_CHAIN("I/O error\n");
				return -EIO;
			}

			sum_dll_cmd += cmd_phase_sel;
			sum_dll_data += data_phase_sel;
			tuning_repeat++;
		}
		sum_dll_cmd /= tuning_repeat;
		sum_dll_data /= tuning_repeat;

	} else {
		// if slower than 100M, only use phase to scan
		sum_dll_cmd = 10;
		sum_dll_data = 10;
	}

	sdiohost_set_dllresult(host, &sum_dll_cmd, &sum_dll_data);
	// temp use
	sdiohost_set_phasecmd(host, 3);
	sdiohost_set_phasedata(host, 3);

	// tuning delay chain
	for (tuning_repeat = 0; tuning_repeat < TUNING_TIMES; tuning_repeat++) {
		mmc_send_tuning(mmc, opcode, NULL);

		det_cmd_out |= sdiohost_get_detcmdout(host);
		det_data_out |= sdiohost_get_detdataout(host);
	}

	if (mmc->ios.clock > 100000000) {
		/* TODO: review threshold */
		nvt_mmc_check_edge_dll(host, det_cmd_out, sample_clk_edge, &cmd_phase_sel, &cmd_zero_len, SDIO_PHASE_TYPE_CMD);
		/* TODO: review threshold */
		nvt_mmc_check_edge_dll(host, det_data_out, sample_clk_edge, &data_phase_sel, &data_zero_len, SDIO_PHASE_TYPE_DATA);
	} else {
		// if slower than 100M, only use phase to scan
		/* TODO: review threshold */
		nvt_mmc_check_edge(host, det_cmd_out, sample_clk_edge, &cmd_phase_sel, &cmd_zero_len, SDIO_PHASE_TYPE_CMD);
		/* TODO: review threshold */
		nvt_mmc_check_edge(host, det_data_out, sample_clk_edge, &data_phase_sel, &data_zero_len, SDIO_PHASE_TYPE_DATA);
	}


	// check again
	if (cmd_zero_len >= SDIO_EDGE_RESULT_THD && data_zero_len >= SDIO_EDGE_RESULT_THD) {
		goto tuning_success;
	} else {
		dev_err(mmc_dev(host->mmc), "tuning failed, data_phase(%d) whose zero_len(%d) < threshold(%d)\n", data_phase_sel, data_zero_len, SDIO_EDGE_RESULT_THD);
		dev_err(mmc_dev(host->mmc), "tuning failed, cmd_phase(%d) whose zero_len(%d) < threshold(%d)\n", cmd_phase_sel, cmd_zero_len, SDIO_EDGE_RESULT_THD);
		dev_err(mmc_dev(host->mmc), "dll_cmd = 0x%x, dll_data = 0x%x\n", sum_dll_cmd, sum_dll_data);
		return -EIO;
	}

tuning_success:
	if (mmc->ios.timing == MMC_TIMING_MMC_HS200) {
		dev_info(mmc_dev(host->mmc), "HS200 tuning pass\n");

		sdiohost_set_phasecmd(host, cmd_phase_sel);
		sdiohost_set_phasedata(host, data_phase_sel);
		sdiohost_setphyrst(host);

		// HS400 5.0 will used cmd phase
		host->dly_cmd_phase = cmd_phase_sel;
		host->dly_cmd_dll = sum_dll_cmd;
	}
	else if (mmc->ios.timing == MMC_TIMING_UHS_SDR50 \
	|| mmc->ios.timing == MMC_TIMING_UHS_SDR104) {

		dev_info(mmc_dev(host->mmc), "SDR50/SDR104 tuning pass\n");

		sdiohost_set_phasecmd(host, cmd_phase_sel);
		sdiohost_set_phasedata(host, data_phase_sel);
		sdiohost_setphyrst(host);

		// reset to -1 for sdr50 and sdr104
		host->dly_cmd_phase = -1;
		host->dly_cmd_dll = -1;
		host->dly_data_phase = -1;
		host->dly_data_dll = -1;
	}

	SDIO_CHAIN("[cmd_det(0x%08x) data_det(0x%08x)] [cmd_phase(%d) data_phase(%d) ]\n", det_cmd_out, det_data_out, cmd_phase_sel, data_phase_sel);
	SDIO_CHAIN("dll_cmd = 0x%x, dll_data = 0x%x\n", sum_dll_cmd, sum_dll_data);

	return E_OK;
}

void nvt_mmc_hs400_complete_with_dLL(struct mmc_host *mmc)
{
	struct mmc_nvt_host *host = mmc_priv(mmc);
	const struct nvt_mmc_host_delay_cfg *cfg;
	const struct nvt_mmc_delay_clock_setting *setting;
	u32 cmd_dll_sel = 0, data_dll_sel = 0;

	if (!nvt_mmc_delay_cfg || host->id >= nvt_mmc_delay_cfg_num) {
		return;
	}

	cfg = &nvt_mmc_delay_cfg[host->id];
	setting = nvt_mmc_get_delay_setting(host, mmc->ios.clock);

	if (host->ishs400es) {
		cmd_dll_sel = cfg->cmd_dll;
		data_dll_sel = cfg->data_dll;
		host->dly_data_phase = setting ? setting->data_phase : 0;
		host->dly_data_dll = data_dll_sel;
		host->dly_cmd_phase = cfg->cmd_phase;
		host->dly_cmd_dll = cmd_dll_sel;
		sdiohost_set_dllresult(host, &cmd_dll_sel, &data_dll_sel);
		sdiohost_set_phasecmd(host, host->dly_cmd_phase);
		sdiohost_set_phasedata(host, host->dly_data_phase);
		sdiohost_setphyrst(host);
		dev_info(mmc_dev(host->mmc), "HS400es: [cmd_phase(%d) data_phase(%d) dll_cmd(%d), dll_data(%d)]",
			host->dly_cmd_phase, host->dly_data_phase, host->dly_cmd_dll, host->dly_data_dll);
	} else {
		/* Use customer setting. */
		if (host->need_tuning == false) {
			return;
		}

		cmd_dll_sel = host->dly_cmd_dll;
		data_dll_sel = cfg->data_dll;
		host->dly_data_phase = setting ? setting->data_phase : 0;
		host->dly_data_dll = data_dll_sel;
		sdiohost_set_dllresult(host, &cmd_dll_sel, &data_dll_sel);
		sdiohost_set_phasecmd(host, host->dly_cmd_phase);
		sdiohost_set_phasedata(host, host->dly_data_phase);
		sdiohost_setphyrst(host);
		dev_info(mmc_dev(host->mmc), "HS400: [cmd_phase(%d) data_phase(%d) dll_cmd(%d), dll_data(%d)]",
			host->dly_cmd_phase, host->dly_data_phase, host->dly_cmd_dll, host->dly_data_dll);
	}

	/* Reset the cached delay values for set_ios tuning check. */
	host->dly_cmd_phase = -1;
	host->dly_data_phase = -1;
	host->dly_cmd_dll = -1;
	host->dly_data_dll = -1;
}

int nvt_mmc_auto_tuning_manual_indly(struct mmc_host *mmc, u32 opcode)
{
	struct mmc_nvt_host *host = mmc_priv(mmc);
	const struct nvt_mmc_host_delay_cfg *delay_cfg = NULL;
	u32 tuned_indly = 0;
	u32 target_indly;
	bool has_tuned_indly = false;

	if (nvt_mmc_delay_cfg && host->id < nvt_mmc_delay_cfg_num) {
		delay_cfg = &nvt_mmc_delay_cfg[host->id];
	}

	if (!delay_cfg || delay_cfg->chain_type != NVT_MMC_DELAY_CHAIN_MANUAL_INDLY) {
		dev_err(mmc_dev(host->mmc), "invalid manual indly chain type, host(%d)\n", host->id);
		return -EINVAL;
	}

	/* Scan indly only in engineering mode. */
	if (host->engineer_mode || scan_indly_engineering_mode) {
		if (nvt_mmc_tuning_with_indly(mmc, opcode, &tuned_indly)) {
			return -EIO;
		}
		has_tuned_indly = true;
	}

	if (host->indly_sel >= 0) {
		target_indly = host->indly_sel;
	} else if (has_tuned_indly) {
		target_indly = tuned_indly;
	} else {
		target_indly = nvt_mmc_get_indly(host->id, mmc->ios.clock);
	}

	sdiohost_setphyclkindly(host, target_indly);
	sdiohost_setphyrst(host);

	if (mmc_send_tuning(mmc, opcode, NULL)) {
		pr_err("SDIO%d Tuning Cmd Fail, indly = %3d\r\n", host->id, target_indly);
		return -EIO;
	}

	host->indly_tuning = target_indly;
	dev_info(mmc_dev(host->mmc), "indly = 0x%x\nindly tuning pass\n", target_indly);

	return E_OK;
}

int nvt_mmc_auto_tuning_phase_unit(struct mmc_host *mmc, u32 opcode)
{
	struct mmc_nvt_host *host = mmc_priv(mmc);
	SDIO_HOST_SAMPLE_CLK_EDGE sample_clk_edge;
	u32 det_cmd_out, det_data_out;
	u32 cmd_phase_sel = 0, data_phase_sel = 0;
	const struct nvt_mmc_host_delay_cfg *delay_cfg = NULL;
	const struct nvt_mmc_delay_clock_setting *setting = nvt_mmc_get_delay_setting(host, mmc->ios.clock);
	u32 dly_phase_unit = setting ? setting->unit : 0;
	u32 repeat, indly_step, tuning_repeat;
	u32 cmd_zero_len, data_zero_len;
    
    if (nvt_mmc_delay_cfg && host->id < nvt_mmc_delay_cfg_num) {
		delay_cfg = &nvt_mmc_delay_cfg[host->id];
	}

	if (!delay_cfg || delay_cfg->chain_type != NVT_MMC_DELAY_CHAIN_AUTO_PHASE) {
		dev_err(mmc_dev(host->mmc), "invalid auto tuning type, host(%d)\n", host->id);
		return -EINVAL;
	}

	// use customer setting
	if ((mmc->ios.clock <= 48000000) ||
		(host->need_tuning == false)) {
		SDIO_CHAIN("bypass tuning, timing(%d) clock(%d) need_tuning(%d)\n", mmc->ios.timing, mmc->ios.clock, host->need_tuning);
		return E_OK;
	}

	// use HS200 paremeter to set HS400 setting
	// do not need to setting here, set at complete
	if (mmc->ios.timing == MMC_TIMING_MMC_HS400) {
		dev_info(mmc_dev(host->mmc), "bypass tuning, HS400\n");
		return E_OK;
	}

	// initial
	mmc->retune_period = 0;
	sdiohost_set_detmode(host, SDIO_HOST_DET_MODE_AUTO);
	sdiohost_set_detdata(host, (mmc->ios.bus_width == MMC_BUS_WIDTH_8));

	// hs200 tuning
	sample_clk_edge = host->neg_sample_edge;
	det_cmd_out = 0;
	det_data_out = 0;

	sdiohost_set_phaseunit(host, dly_phase_unit);
	sdiohost_setphyrst(host);

	/* TODO: add loop to zoom in phase_unit (according to ios.clock) to see the edges */
	for (indly_step = 0; indly_step < SDIO_AUTO_TUNE_INDLT_CNT; indly_step++) {
		for (repeat = 0; repeat < SDIO_AUTO_TUNE_REPEAT; repeat++) {

			sdiohost_set_detclr(host);
			// select indly base for tuning
			if (host->indly_sel >= 0) {
				// customer parameter
				host->indly_tuning = host->indly_sel + (128/SDIO_AUTO_TUNE_INDLT_STEP) * indly_step;
			} else {
				host->indly_tuning = nvt_mmc_get_indly(host->id, mmc->ios.clock) + (128/SDIO_AUTO_TUNE_INDLT_STEP) * indly_step;
			}
			sdiohost_setphyclkindly(host, host->indly_tuning);
			sdiohost_setphyrst(host);
			// receive cmd_rsp/data will trigger cmd/data edge detect respectively
			mmc_send_tuning(mmc, opcode, NULL);

			det_cmd_out = sdiohost_get_detcmdout(host);
			det_data_out = sdiohost_get_detdataout(host);

			/* TODO: review threshold */
			nvt_mmc_check_edge(host, det_cmd_out, sample_clk_edge, &cmd_phase_sel, &cmd_zero_len, SDIO_PHASE_TYPE_CMD);

			/* TODO: review threshold */
			nvt_mmc_check_edge(host, det_data_out, sample_clk_edge, &data_phase_sel, &data_zero_len, SDIO_PHASE_TYPE_DATA);

			if (cmd_zero_len >= SDIO_EDGE_RESULT_THD && data_zero_len >= SDIO_EDGE_RESULT_THD) {
				// this indly setting may ok, start tuning
				for (tuning_repeat = 0; tuning_repeat < TUNING_TIMES; tuning_repeat++) {
					sdiohost_set_detclr(host);

					// receive cmd_rsp/data will trigger cmd/data edge detect respectively
					mmc_send_tuning(mmc, opcode, NULL);

					det_cmd_out |= sdiohost_get_detcmdout(host);
					det_data_out |= sdiohost_get_detdataout(host);
				}

				/* TODO: review threshold */
				nvt_mmc_check_edge(host, det_cmd_out, sample_clk_edge, &cmd_phase_sel, &cmd_zero_len, SDIO_PHASE_TYPE_CMD);
				/* TODO: review threshold */
				nvt_mmc_check_edge(host, det_data_out, sample_clk_edge, &data_phase_sel, &data_zero_len, SDIO_PHASE_TYPE_DATA);

				// check again
				if (cmd_zero_len >= SDIO_EDGE_RESULT_THD && data_zero_len >= SDIO_EDGE_RESULT_THD) {
					goto tuning_success;
				} else {
					dev_err(mmc_dev(host->mmc), "[indly_step(%d) retry(%d)] [cmd_det(0x%08x)(%d) data_det(0x%08x)(%d)] => tuning_repeat fail break\n", indly_step, repeat, det_cmd_out, cmd_zero_len, det_data_out, data_zero_len);
					break;
				}

			} else {
				dev_err(mmc_dev(host->mmc), "[indly_step(%d) retry(%d)] [cmd_det(0x%08x)(%d) data_det(0x%08x)(%d)] => tuning failed\n", indly_step, repeat, det_cmd_out, cmd_zero_len, det_data_out, data_zero_len);
				if (cmd_zero_len < SDIO_EDGE_RESULT_THD) {
					dev_err(mmc_dev(host->mmc), "tuning failed, cmd_phase(%d) whose zero_len(%d) < threshold(%d)\n", cmd_phase_sel, cmd_zero_len, SDIO_EDGE_RESULT_THD);
				}
				if (data_zero_len < SDIO_EDGE_RESULT_THD) {
					dev_err(mmc_dev(host->mmc), "tuning failed, data_phase(%d) whose zero_len(%d) < threshold(%d)\n", data_phase_sel, data_zero_len, SDIO_EDGE_RESULT_THD);
				}
				dev_err(mmc_dev(host->mmc), "indly = 0x%x (tuning)\n", sdiohost_get_indlydata(host));

				if (repeat == (SDIO_AUTO_TUNE_REPEAT - 1) \
						&& indly_step == (SDIO_AUTO_TUNE_INDLT_CNT - 1)) {
					// reset indly
					if (host->indly_sel >= 0) {
						// customer parameter
						sdiohost_setphyclkindly(host, host->indly_sel);
					} else {
						sdiohost_setphyclkindly(host, nvt_mmc_get_indly(host->id, mmc->ios.clock));
					}
					host->indly_tuning = -1;
					return -EIO;
				}
			}
		}
	}

tuning_success:
	dev_info(mmc_dev(host->mmc), "HS200 tuning pass\n");
	sdiohost_setphyclkindly(host, host->indly_tuning);

	// HS400 5.0 will used cmd phase
	host->dly_cmd_phase = cmd_phase_sel;
	sdiohost_set_phasecmd(host, cmd_phase_sel);
	sdiohost_set_phasedata(host, data_phase_sel);
	sdiohost_set_phaseunit(host, dly_phase_unit);
	sdiohost_setphyrst(host);

	dev_info(mmc_dev(host->mmc), "[cmd_det(0x%08x)(%d) data_det(0x%08x)(%d)] [cmd_phase(%d) data_phase(%d) phase_unit(%d)]\n", det_cmd_out, cmd_zero_len, det_data_out, data_zero_len, cmd_phase_sel, data_phase_sel, dly_phase_unit);
	dev_info(mmc_dev(host->mmc), "indly = 0x%x (final)\n", sdiohost_get_indlydata(host));

	return E_OK;
}

void nvt_mmc_hs400_complete_phase_unit(struct mmc_host *mmc)
{
	struct mmc_nvt_host *host = mmc_priv(mmc);
	const struct nvt_mmc_host_delay_cfg *cfg = NULL;
	const struct nvt_mmc_delay_clock_setting *setting;

	/* Use customer setting. */
	if (host->need_tuning == false) {
		return;
	}

	if (nvt_mmc_delay_cfg && host->id < nvt_mmc_delay_cfg_num) {
		cfg = &nvt_mmc_delay_cfg[host->id];
	}

	setting = nvt_mmc_get_delay_setting(host, mmc->ios.clock);
	if (setting) {
		host->dly_data_phase = setting->data_phase;
		host->dly_phase_unit = setting->unit;
	}

	sdiohost_set_phasecmd(host, host->dly_cmd_phase);
	if (!cfg || cfg->chain_type != NVT_MMC_DELAY_CHAIN_MANUAL_INDLY) {
		sdiohost_set_phasedata(host, host->dly_data_phase);
		sdiohost_set_phaseunit(host, host->dly_phase_unit);
	}
	sdiohost_setphyrst(host);
	SDIO_CHAIN("HS400: [cmd_phase(%d) data_phase(%d) phase_unit(%d)]\n", host->dly_cmd_phase, host->dly_data_phase, host->dly_phase_unit);

	/* Reset the cached delay values for set_ios tuning check. */
	host->dly_cmd_phase = -1;
	host->dly_data_phase = -1;
	host->dly_phase_unit = -1;
}
