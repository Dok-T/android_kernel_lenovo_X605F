// SPDX-License-Identifier: GPL-2.0-only
/*
 * Bayhub BH201 bridge between the SoC and the microSD of the Lenovo TB-X605F.
 *
 * Port of the BH201 code of the Lenovo 3.18 sdhci-msm driver (Bayhub "stage 3
 * patch RC8.2.0").
 *
 * The bridge has no address of its own. After the card is deselected with
 * CMD7, it takes the next CMD24 to block 0 as a write of its 64 bytes of
 * configuration and the next CMD17 as a read of its status. A card that is
 * not selected ignores both.
 *
 * SDR50 and SDR104 need two phases of the bridge, 11 steps each: sela, on the
 * side of the host, and selb, on the side of the card. The output tuning
 * sends CMD19 with every sela, reads in the status which selb passed, tells
 * the bridge to avoid the failed ones and ends in the middle of the windows.
 * Some failures need another DLL voltage or drive strength: the tuning then
 * returns an error, and the next card initialisation loads the new
 * configuration.
 */

#include <linux/bitops.h>
#include <linux/mmc/card.h>
#include <linux/mmc/host.h>
#include <linux/mmc/mmc.h>
#include <linux/mmc/sd.h>
#include <linux/mmc/slot-gpio.h>
#include <linux/scatterlist.h>
#include <linux/slab.h>

#include "sdhci-msm.h"

#define BH201_PHASES		11
#define BH201_PHASE_MASK	0x7ff
/* Phases to try first when every selb passes, and their middle */
#define BH201_SDR104_SELB	0x3ff
#define BH201_SDR104_SELB_MID	5
#define BH201_SDR50_SELB	0x77f
#define BH201_SDR50_SELB_MID	2
/* sela that SDR50 may use, less those that gave a command CRC error */
#define BH201_SDR50_SELA	0x71f
/* With fewer good selb than this, raise the drive strength */
#define BH201_MIN_SELB		7

#define BH201_CFG_WORDS		16
#define BH201_CFG_BITS		(BH201_CFG_WORDS * 24)
#define BH201_BLOCK		512
#define BH201_DLL_VOLTAGES	4
#define BH201_CMD_TIMEOUT_MS	150
/* Failed initialisations and data errors before a slower mode */
#define BH201_MAX_FAILURES	4
#define BH201_MAX_DATA_ERRORS	5

#define BH201_UHS_CAPS	(MMC_CAP_UHS_SDR12 | MMC_CAP_UHS_SDR25 | \
			 MMC_CAP_UHS_SDR50 | MMC_CAP_UHS_SDR104 | \
			 MMC_CAP_UHS_DDR50)
#define BH201_FAST_CAPS	(MMC_CAP_UHS_SDR104 | MMC_CAP_UHS_DDR50)

struct bh201_field {
	u16 offset;
	u8 bits;
};

/* Fields of the configuration */
static const struct bh201_field cfg_inject_100m = { 81, 11 };
static const struct bh201_field cfg_inject_200m = { 93, 11 };
static const struct bh201_field cfg_sela_100m = { 126, 4 };
static const struct bh201_field cfg_sela_200m = { 130, 4 };
static const struct bh201_field cfg_selb_100m = { 140, 4 };
static const struct bh201_field cfg_selb_200m = { 144, 4 };
static const struct bh201_field cfg_hw_tuning_100m = { 171, 1 };
static const struct bh201_field cfg_hw_tuning_200m = { 172, 1 };
static const struct bh201_field cfg_cmd19_count = { 173, 6 };
static const struct bh201_field cfg_selb_100m_en = { 183, 1 };
static const struct bh201_field cfg_selb_200m_en = { 184, 1 };
static const struct bh201_field cfg_inject_en = { 357, 1 };

/* First bit of the two results of 64 CMD19 in the status */
#define BH201_STATUS_ALL_SELB	14
#define BH201_STATUS_TX_SELB	205

static const u32 bh201_default_cfg[BH201_CFG_WORDS] = {
	0x07000000, 0x07364022, 0x01015412, 0x01062400,
	0x10400076, 0x00025432, 0x01046076, 0x62011000,
	0x30503106, 0x64141711, 0x10007513, 0x00336200,
	0x00020006, 0x40000400, 0x12200310, 0x4b424277,
};

/* Words 8 and 9 of the configuration */
static const u32 bh201_dll_voltage[BH201_DLL_VOLTAGES][2] = {
	{ 0x30503106, 0x64141711 },
	{ 0x31503106, 0x64141711 },
	{ 0x30503106, 0x64141751 },
	{ 0x31503106, 0x64141751 },
};

enum bh201_result {
	BH201_NOT_TUNED,
	BH201_PASS,
	BH201_FAIL,
	BH201_AGAIN,
};

struct bh201_mode {
	u32 tx_selb[BH201_PHASES];	/* good selb of each sela, card side */
	u32 all_selb[BH201_PHASES];	/* good selb of each sela, both sides */
	u32 tx_history;			/* selb that never failed */
	u32 dll_unlocks[BH201_DLL_VOLTAGES];
};

struct sdhci_msm_bh201 {
	struct sdhci_host *host;
	u32 cfg[BH201_CFG_WORDS];
	u8 *buf;			/* one block, for DMA */

	struct bh201_mode sdr50;
	struct bh201_mode sdr104;
	enum bh201_result result[BH201_PHASES];	/* of each sela */
	u32 selb_range;			/* selb that the bridge may use */
	int first_selb;
	int cur_sela;
	int def_sela_100m;
	int def_sela_200m;
	bool tuned;

	/* Asked by a failed tuning to the next initialisation */
	bool new_dll_voltage;
	bool keep_cfg;
	u8 new_drive_strength;
	int dll_voltage;
	bool dll_voltage_tried[BH201_DLL_VOLTAGES];

	u32 cmd_errors;			/* interrupts of the last request */
	bool cmd_crc_error;
	u32 sdr50_sela;

	/* Slower modes for a card that does not work at full speed */
	u32 uhs_caps;
	unsigned int failures;
	unsigned int data_errors;
	u32 data_errors_seen;
};

static struct sdhci_msm_bh201 *to_bh201(struct sdhci_host *host)
{
	struct sdhci_pltfm_host *pltfm_host = sdhci_priv(host);
	struct sdhci_msm_host *msm_host = pltfm_host->priv;

	return msm_host->bh201;
}

static bool bh201_is_sdr104(struct sdhci_msm_bh201 *bh)
{
	return bh->host->timing == MMC_TIMING_UHS_SDR104;
}

static struct bh201_mode *bh201_mode(struct sdhci_msm_bh201 *bh)
{
	return bh201_is_sdr104(bh) ? &bh->sdr104 : &bh->sdr50;
}

/* Six bits of the configuration in each byte, the last ones first */
static void bh201_cfg_bit(unsigned int bit, unsigned int *byte, u8 *mask)
{
	static const u8 pos[6] = { 6, 5, 4, 2, 1, 0 };

	bit = BH201_CFG_BITS - 1 - bit;
	*byte = bit / 6;
	*mask = BIT(pos[bit % 6]);
}

static u32 bh201_cfg_get(struct sdhci_msm_bh201 *bh,
			 const struct bh201_field *field)
{
	u8 *cfg = (u8 *)bh->cfg;
	unsigned int byte, i;
	u32 val = 0;
	u8 mask;

	for (i = 0; i < field->bits; i++) {
		bh201_cfg_bit(field->offset + i, &byte, &mask);
		if (cfg[byte] & mask)
			val |= BIT(i);
	}
	return val;
}

static void bh201_cfg_set(struct sdhci_msm_bh201 *bh,
			  const struct bh201_field *field, u32 val)
{
	u8 *cfg = (u8 *)bh->cfg;
	unsigned int byte, i;
	u8 mask;

	for (i = 0; i < field->bits; i++) {
		bh201_cfg_bit(field->offset + i, &byte, &mask);
		if (val & BIT(i))
			cfg[byte] |= mask;
		else
			cfg[byte] &= ~mask;
	}
}

static u64 bh201_status_get(const u8 *status, unsigned int offset)
{
	u64 val = 0;
	unsigned int i;

	for (i = 0; i < 64; i++)
		if (status[(offset + i) / 8] & BIT((offset + i) % 8))
			val |= BIT_ULL(i);
	return val;
}

/* The CMD19 use the selb in turn: a selb is good if it never failed */
static u32 bh201_fold_result(u64 raw)
{
	u32 selb = BH201_PHASE_MASK;
	unsigned int i;

	for (i = 0; i < 64; i++)
		if (!(raw & BIT_ULL(i)))
			selb &= ~BIT(i % BH201_PHASES);
	return selb;
}

static int bh201_next(int phase)
{
	return (phase + 1) % BH201_PHASES;
}

static int bh201_prev(int phase)
{
	return (phase + BH201_PHASES - 1) % BH201_PHASES;
}

static bool bh201_too_few(u32 selb)
{
	return hweight32(selb & BH201_PHASE_MASK) < BH201_MIN_SELB;
}

/* Longest run of good phases, on the ring */
static u32 bh201_longest_run(u32 phases)
{
	u32 best = 0;
	int i, j;

	if (!phases || phases == BH201_PHASE_MASK)
		return phases;

	for (i = 0; i < BH201_PHASES; i++) {
		u32 run = 0;

		if (phases & BIT(i))
			continue;
		for (j = bh201_next(i); phases & BIT(j); j = bh201_next(j))
			run |= BIT(j);
		if (hweight32(run) > hweight32(best))
			best = run;
	}
	return best;
}

/* Middle of the longest run of good phases, as Lenovo rounds it */
static int bh201_middle(u32 phases)
{
	u8 len[BH201_PHASES + 1];
	u8 start[BH201_PHASES + 1];
	int first_bad = 0, best = 0;
	int i, j = 0;

	memset(len, 0, sizeof(len));
	memset(start, 1, sizeof(start));

	if (phases != BH201_PHASE_MASK)
		first_bad = ffz(phases);

	/* start is the bad phase before the run */
	for (i = 0; i < BH201_PHASES; i++) {
		int phase = (first_bad + i) % BH201_PHASES;

		if (phases & BIT(phase))
			len[j]++;
		else
			j++;
		if (!len[j])
			start[j] = phase;
	}
	for (i = 1; i < BH201_PHASES; i++)
		if (len[i] > len[best])
			best = i;

	return (start[best] + (len[best] + 1) / 2 + !(len[best] % 2)) %
		BH201_PHASES;
}

/*
 * Remove the failed phases from the range. The first time, also remove the
 * neighbours of one or two failed phases.
 */
static void bh201_limit_selb(struct sdhci_msm_bh201 *bh, u32 good)
{
	u32 bad = ~good & BH201_PHASE_MASK;
	int i;

	if (bh->selb_range == BH201_PHASE_MASK &&
	    (hweight32(bad) == 1 || hweight32(bad) == 2)) {
		for (i = 0; i < BH201_PHASES; i++)
			if (good & BIT(bh201_prev(i)) && !(good & BIT(i)))
				break;
		good &= ~BIT(bh201_prev(i));
		for (i = 0; i < BH201_PHASES; i++)
			if (good & BIT(bh201_next(i)) && !(good & BIT(i)))
				break;
		good &= ~BIT(bh201_next(i));
	}

	bh->selb_range = bh201_longest_run(bh->selb_range & good);
	bh201_mode(bh)->tx_history &= bh->selb_range;
}

/*
 * The status was read but the card did not answer to CMD7: find the selb of
 * the last failure of the burst.
 */
static u32 bh201_last_failure(int start, u64 raw, int count)
{
	int last = start + count - 1;
	u32 good = BH201_PHASE_MASK;
	int i, j;

	for (i = 0; i < count; i++)
		if (!(raw & BIT_ULL(last - i)))
			break;
	if (i == count)
		return good & ~BIT(last % BH201_PHASES);

	for (i = 0; i < count; i++)
		if (raw & BIT_ULL(last - i))
			break;
	/* All the failures at the end come from the first of them */
	for (j = i - 2; j >= 0; j--)
		raw |= BIT_ULL(last - j);
	for (j = 0; j < count; j++)
		if (!(raw & BIT_ULL(last - j)) && last - j < BH201_PHASES)
			good &= ~BIT(last - j);
	return good;
}

static void bh201_reset_lines(struct sdhci_msm_bh201 *bh)
{
	bh->host->ops->reset(bh->host, SDHCI_RESET_CMD | SDHCI_RESET_DATA);
}

static int bh201_send_cmd(struct sdhci_msm_bh201 *bh, struct mmc_command *cmd,
			  int retries)
{
	bh->cmd_errors = 0;
	return mmc_wait_for_cmd(bh->host->mmc, cmd, retries);
}

static int bh201_deselect(struct sdhci_msm_bh201 *bh)
{
	struct mmc_command cmd = {};

	cmd.opcode = MMC_SELECT_CARD;
	cmd.flags = MMC_RSP_NONE | MMC_CMD_AC;
	return bh201_send_cmd(bh, &cmd, 3);
}

/* Returns an error only if the card does not answer */
static int bh201_select(struct sdhci_msm_bh201 *bh)
{
	struct mmc_card *card = bh->host->mmc->card;
	struct mmc_command cmd = {};
	int err;

	cmd.opcode = MMC_SELECT_CARD;
	cmd.sw_timeout_ms = BH201_CMD_TIMEOUT_MS;
	if (card) {
		cmd.arg = card->rca << 16;
		cmd.flags = MMC_RSP_R1 | MMC_CMD_AC;
	} else {
		cmd.flags = MMC_RSP_NONE | MMC_CMD_AC;
	}

	err = bh201_send_cmd(bh, &cmd, 0);
	if (err == -EILSEQ && (bh->cmd_errors & SDHCI_INT_CRC) &&
	    !(bh->cmd_errors & SDHCI_INT_TIMEOUT)) {
		struct mmc_command sync = {};

		bh201_reset_lines(bh);
		sync.opcode = 5;
		sync.flags = MMC_RSP_SPI_R4 | MMC_RSP_R4 | MMC_CMD_BCR;
		bh201_send_cmd(bh, &sync, 0);
		bh201_reset_lines(bh);
		return 0;
	}
	if (err == -ETIMEDOUT && (bh->cmd_errors & SDHCI_INT_TIMEOUT)) {
		bh201_reset_lines(bh);
		return err;
	}
	return 0;
}

/* With SDR50, a CRC error excludes the current sela and its neighbours */
static void bh201_check_crc(struct sdhci_msm_bh201 *bh)
{
	if (bh->cmd_errors & (SDHCI_INT_CRC | SDHCI_INT_INDEX))
		bh->cmd_crc_error = true;
}

/* One block to or from the bridge, in bh->buf. The card must be deselected. */
static int bh201_transfer(struct sdhci_msm_bh201 *bh, bool write)
{
	struct mmc_request mrq = {};
	struct mmc_command cmd = {};
	struct mmc_data data = {};
	struct scatterlist sg;

	sg_init_one(&sg, bh->buf, BH201_BLOCK);
	cmd.opcode = write ? MMC_WRITE_BLOCK : MMC_READ_SINGLE_BLOCK;
	cmd.flags = MMC_RSP_R1 | MMC_CMD_ADTC;
	cmd.sw_timeout_ms = BH201_CMD_TIMEOUT_MS;
	data.blksz = BH201_BLOCK;
	data.blocks = 1;
	data.flags = write ? MMC_DATA_WRITE : MMC_DATA_READ;
	data.timeout_ns = NSEC_PER_SEC;
	data.sg = &sg;
	data.sg_len = 1;
	mrq.cmd = &cmd;
	mrq.data = &data;

	bh->cmd_errors = 0;
	mmc_wait_for_req(bh->host->mmc, &mrq);
	return cmd.error ? cmd.error : data.error;
}

/*
 * A card that missed CMD7 would take the configuration as its block 0. Not in
 * the Lenovo code: ask the card, and do not write if it says that it is still
 * selected. No answer is normal with a phase that does not work.
 */
static bool bh201_card_selected(struct sdhci_msm_bh201 *bh)
{
	struct mmc_card *card = bh->host->mmc->card;
	int tries;

	if (!card)
		return false;

	for (tries = 0; tries < 3; tries++) {
		struct mmc_command cmd = {};

		cmd.opcode = MMC_SEND_STATUS;
		cmd.arg = card->rca << 16;
		cmd.flags = MMC_RSP_R1 | MMC_CMD_AC;
		cmd.sw_timeout_ms = BH201_CMD_TIMEOUT_MS;
		if (bh201_send_cmd(bh, &cmd, 0) ||
		    R1_CURRENT_STATE(cmd.resp[0]) <= R1_STATE_STBY)
			return false;
		bh201_deselect(bh);
	}
	return true;
}

/* Write the configuration. False if the card does not come back. */
static bool bh201_write_cfg(struct sdhci_msm_bh201 *bh)
{
	if (bh201_deselect(bh))
		return true;
	if (bh201_card_selected(bh)) {
		dev_err(mmc_dev(bh->host->mmc),
			"BH201: card still selected, configuration not written\n");
		return false;
	}
	if (bh201_deselect(bh) || bh201_deselect(bh))
		return true;

	memset(bh->buf, 0, BH201_BLOCK);
	memcpy(bh->buf, bh->cfg, sizeof(bh->cfg));
	/* The bridge does not always answer */
	bh201_transfer(bh, true);
	bh201_check_crc(bh);

	if (bh201_deselect(bh))
		return true;
	return !bh201_select(bh);
}

/* False if the card does not come back; *read_ok if the status is valid */
static bool bh201_read_status(struct sdhci_msm_bh201 *bh, bool *read_ok,
			      u64 *tx_raw, u32 *all_selb)
{
	u64 all_raw;

	*read_ok = false;
	if (bh201_deselect(bh) || bh201_deselect(bh))
		return false;

	memset(bh->buf, 0, BH201_BLOCK);
	*read_ok = !bh201_transfer(bh, false);
	bh201_check_crc(bh);
	*tx_raw = bh201_status_get(bh->buf, BH201_STATUS_TX_SELB);
	all_raw = bh201_status_get(bh->buf, BH201_STATUS_ALL_SELB);
	*all_selb = bh201_fold_result(all_raw);

	if (bh201_deselect(bh))
		return false;
	return !bh201_select(bh);
}

static bool bh201_set_phases(struct sdhci_msm_bh201 *bh, int sela, int selb,
			     bool hw_tuning)
{
	bh201_cfg_set(bh, &cfg_sela_100m, sela);
	bh201_cfg_set(bh, &cfg_sela_200m, sela);
	bh201_cfg_set(bh, &cfg_selb_100m, selb);
	bh201_cfg_set(bh, &cfg_selb_200m, selb);
	bh201_cfg_set(bh, &cfg_selb_100m_en, 1);
	bh201_cfg_set(bh, &cfg_selb_200m_en, 1);
	bh201_cfg_set(bh, &cfg_hw_tuning_100m, hw_tuning);
	bh201_cfg_set(bh, &cfg_hw_tuning_200m, hw_tuning);
	return bh201_write_cfg(bh);
}

/* First phase and number of CMD19 for the range of selb */
static void bh201_set_burst(struct sdhci_msm_bh201 *bh)
{
	u32 range = bh->selb_range;
	int start = 0;
	int i;

	for (i = 0; i < BH201_PHASES; i++) {
		if (!(range & BIT(i)) && (range & BIT(bh201_next(i)))) {
			start = bh201_next(i);
			break;
		}
	}
	bh->first_selb = start;
	bh201_cfg_set(bh, &cfg_selb_100m, start);
	bh201_cfg_set(bh, &cfg_selb_200m, start);
	bh201_cfg_set(bh, &cfg_cmd19_count, hweight32(range));
}

/* Tell the bridge which selb to avoid */
static void bh201_inject(struct sdhci_msm_bh201 *bh, bool write)
{
	int tries;

	for (tries = 0; tries < 5; tries++) {
		bh201_cfg_set(bh, &cfg_inject_en, 1);
		bh201_cfg_set(bh, &cfg_inject_200m, bh->selb_range);
		bh201_cfg_set(bh, &cfg_inject_100m, bh->selb_range);
		if (!write || bh201_write_cfg(bh))
			return;

		bh201_limit_selb(bh, BH201_PHASE_MASK & ~BIT(bh->first_selb));
		bh201_set_burst(bh);
		if (bh201_too_few(bh->selb_range))
			return;
	}
}

static int bh201_next_selb(struct sdhci_msm_bh201 *bh)
{
	if (bh->selb_range != BH201_PHASE_MASK)
		return bh->first_selb;
	return bh201_is_sdr104(bh) ? BH201_SDR104_SELB_MID :
				     BH201_SDR50_SELB_MID;
}

static void bh201_raise_drive_strength(struct sdhci_msm_bh201 *bh)
{
	u32 strength = min_t(u32, (bh->cfg[15] >> 28) + 1, 7);

	bh->new_drive_strength = strength;
	bh->cfg[15] &= 0x0f0fffff;
	bh->cfg[15] |= strength << 28 | strength << 20;
	dev_info(mmc_dev(bh->host->mmc), "BH201: drive strength %u\n",
		 strength);
}

static void bh201_change_dll_voltage(struct sdhci_msm_bh201 *bh)
{
	u32 *unlocks = bh201_mode(bh)->dll_unlocks;
	int cur = bh->dll_voltage;
	int next = -1;
	int i;

	unlocks[cur]++;
	bh->dll_voltage_tried[cur] = true;
	for (i = 1; i < BH201_DLL_VOLTAGES; i++) {
		int v = (cur + i) % BH201_DLL_VOLTAGES;

		if (!bh->dll_voltage_tried[v] &&
		    (next < 0 || unlocks[v] < unlocks[next]))
			next = v;
	}
	if (next < 0)
		next = (cur + 1) % BH201_DLL_VOLTAGES;
	bh->dll_voltage = next;
	bh->new_dll_voltage = true;
	dev_info(mmc_dev(bh->host->mmc), "BH201: DLL voltage %d\n", next);
}

static void bh201_forget_phases(struct sdhci_msm_bh201 *bh)
{
	int i;

	for (i = 0; i < BH201_PHASES; i++) {
		bh->sdr50.tx_selb[i] = BH201_PHASE_MASK;
		bh->sdr50.all_selb[i] = BH201_PHASE_MASK;
		bh->sdr104.tx_selb[i] = BH201_PHASE_MASK;
		bh->sdr104.all_selb[i] = BH201_PHASE_MASK;
		bh->result[i] = BH201_NOT_TUNED;
	}
	bh->sdr50.tx_history = BH201_PHASE_MASK;
	bh->sdr104.tx_history = BH201_PHASE_MASK;
	bh->selb_range = BH201_PHASE_MASK;
	bh->tuned = false;
}

static void bh201_reset_tuning(struct sdhci_msm_bh201 *bh)
{
	bh201_forget_phases(bh);
	bh->new_dll_voltage = false;
	bh->new_drive_strength = 0;
	bh->keep_cfg = false;
	bh->cmd_crc_error = false;
	bh->sdr50_sela = BH201_SDR50_SELA;
}

/* 16 CMD19 for the bridge; the host has no phase of its own at 100 MHz */
static int bh201_tuning_sdr50(struct sdhci_msm_bh201 *bh)
{
	int i;

	for (i = 0; i < 16; i++) {
		struct mmc_request mrq = {};
		struct mmc_command cmd = {};
		struct mmc_data data = {};
		struct scatterlist sg;

		cmd.opcode = MMC_SEND_TUNING_BLOCK;
		cmd.flags = MMC_RSP_R1 | MMC_CMD_ADTC;
		data.blksz = 64;
		data.blocks = 1;
		data.flags = MMC_DATA_READ;
		data.timeout_ns = 30 * NSEC_PER_MSEC;
		data.sg = &sg;
		data.sg_len = 1;
		sg_init_one(&sg, bh->buf, 64);
		mrq.cmd = &cmd;
		mrq.data = &data;

		bh201_reset_lines(bh);
		bh->cmd_errors = 0;
		mmc_wait_for_req(bh->host->mmc, &mrq);

		bh201_check_crc(bh);
		if (cmd.error == -ETIMEDOUT && !i)
			return -ETIMEDOUT;
	}
	return 0;
}

static int bh201_host_tuning(struct sdhci_msm_bh201 *bh)
{
	if (bh201_is_sdr104(bh))
		return sdhci_msm_bridge_tuning(bh->host);
	return bh201_tuning_sdr50(bh);
}

/* Use the result of the CMD19 sent with this sela. False to start again. */
static bool bh201_use_result(struct sdhci_msm_bh201 *bh, int sela, int selb)
{
	struct bh201_mode *mode = bh201_mode(bh);
	int count = bh201_cfg_get(bh, &cfg_cmd19_count);
	bool again = false;
	bool card_ok, read_ok;
	u32 tx_selb, all_selb;
	u64 tx_raw;

	card_ok = bh201_read_status(bh, &read_ok, &tx_raw, &all_selb);
	if (!card_ok) {
		if (read_ok)
			bh201_limit_selb(bh, bh201_last_failure(selb, tx_raw,
								count));
		return false;
	}
	if (!read_ok) {
		bh->result[sela] = BH201_FAIL;
		mode->all_selb[sela] = 0;
		return true;
	}

	tx_selb = bh201_fold_result(tx_raw);
	mode->all_selb[sela] &= all_selb;
	if (tx_selb != BH201_PHASE_MASK) {
		again = hweight32(tx_selb) < BH201_PHASES - 3;
		if (!tx_selb)
			tx_selb = bh201_last_failure(selb, tx_raw, count);
		bh201_limit_selb(bh, tx_selb);
		mode->tx_selb[sela] &= tx_selb;
		mode->tx_history &= tx_selb;
		bh201_set_burst(bh);
		bh201_inject(bh, true);
	}
	bh->result[sela] = again ? BH201_AGAIN : BH201_PASS;
	return true;
}

/* Choose the phases from the results of all the sela */
static void bh201_choose_phases(struct sdhci_msm_bh201 *bh, int *sela,
				int *selb)
{
	struct bh201_mode *mode = bh201_mode(bh);
	u32 good_selb = mode->tx_history & BH201_PHASE_MASK;
	u32 good_sela = 0;
	int worst = 0;
	int worst_count = BH201_PHASES + 1;
	int i, j;

	/* Drop the diagonal with the fewest good results */
	for (i = 0; i < BH201_PHASES; i++) {
		int count = 0;

		for (j = 0; j < BH201_PHASES; j++)
			if (mode->all_selb[j] & BIT((i + j) % BH201_PHASES))
				count++;
		if (count < worst_count) {
			worst = i;
			worst_count = count;
		}
	}
	for (i = 0; i < BH201_PHASES; i++) {
		mode->all_selb[i] &= ~BIT((worst + i) % BH201_PHASES);
		mode->all_selb[i] &= good_selb;
	}

	if (good_selb == BH201_PHASE_MASK)
		good_selb = bh201_is_sdr104(bh) ? BH201_SDR104_SELB :
						  BH201_SDR50_SELB;
	if (!good_selb)
		return;		/* keep the phases of the default */

	*selb = bh201_middle(good_selb);
	for (i = 0; i < BH201_PHASES; i++)
		if (mode->all_selb[i] & BIT(*selb))
			good_sela |= BIT(i);
	*sela = bh201_middle(good_sela);
}

static bool bh201_output_tuning(struct sdhci_msm_bh201 *bh)
{
	struct bh201_mode *mode = bh201_mode(bh);
	int def_sela, def_selb, first_sela, sela, selb;
	bool read_ok;
	u32 all_selb;
	u64 tx_raw;
	int n;

	bh->new_drive_strength = 0;
	bh->new_dll_voltage = false;

	/* Lenovo takes the default of selb from the field of sela */
	def_sela = bh201_is_sdr104(bh) ? bh->def_sela_200m : bh->def_sela_100m;
	def_selb = def_sela;
	first_sela = def_sela;
	selb = def_selb;
	if (bh->keep_cfg) {
		bh->keep_cfg = false;
		first_sela = bh->cur_sela;
		selb = bh->first_selb;
	}

	for (n = 0; n < BH201_PHASES; n++) {
		int passes = 0;
		int again = 0;

		sela = (first_sela + n) % BH201_PHASES;
		bh->cur_sela = sela;
		if (bh->result[sela] != BH201_NOT_TUNED)
			continue;
retry:
		bh201_reset_lines(bh);
		if (!n) {
			int err;

			/* The bridge already has the phases */
			if (bh->selb_range == BH201_PHASE_MASK)
				passes = 3;
			err = bh201_host_tuning(bh);
			if (err == -ETIMEDOUT) {
				bh201_change_dll_voltage(bh);
				bh201_forget_phases(bh);
				return false;
			}
			if (err)
				goto failed;
		} else if (!bh201_is_sdr104(bh) &&
			   !(bh->sdr50_sela & BIT(sela))) {
			mode->all_selb[sela] = 0;
			goto next;
		} else {
			if (!bh201_set_phases(bh, sela, selb, true)) {
				bh201_limit_selb(bh, ~BIT(selb));
				bh201_set_burst(bh);
				bh201_inject(bh, true);
				if (bh201_too_few(bh->selb_range)) {
					bh201_raise_drive_strength(bh);
					return false;
				}
				selb = bh201_next_selb(bh);
				bh->result[sela] = BH201_AGAIN;
				goto again;
			}
			if (bh201_host_tuning(bh))
				goto failed;
		}

		if (!bh201_use_result(bh, sela, selb)) {
			if (!bh201_too_few(bh->selb_range)) {
				/* Same sela again after a power cycle */
				bh->keep_cfg = true;
				bh201_set_burst(bh);
				bh201_inject(bh, false);
			}
			if (bh201_too_few(bh->selb_range)) {
				bh->keep_cfg = false;
				bh201_raise_drive_strength(bh);
			}
			return false;
		}
		if (bh201_too_few(bh->selb_range)) {
			bh201_raise_drive_strength(bh);
			return false;
		}

		selb = bh201_next_selb(bh);
		if (++passes < 3 && bh->selb_range != BH201_PHASE_MASK)
			goto retry;
again:
		if (bh->result[sela] == BH201_AGAIN) {
			if (++again < 3)
				goto retry;
			goto failed;
		}
next:
		if (!bh201_is_sdr104(bh) && bh->cmd_crc_error) {
			bh->sdr50_sela &= ~(BIT(sela) | BIT(bh201_next(sela)) |
					    BIT(bh201_prev(sela)));
			return false;
		}
		continue;
failed:
		bh->result[sela] = BH201_FAIL;
		mode->all_selb[sela] = 0;
	}

	sela = def_sela;
	selb = def_selb;
	bh201_choose_phases(bh, &sela, &selb);
	bh201_set_phases(bh, sela, selb, false);
	if (bh201_host_tuning(bh))
		return false;
	bh201_reset_lines(bh);
	bh201_read_status(bh, &read_ok, &tx_raw, &all_selb);
	bh->tuned = true;
	dev_info(mmc_dev(bh->host->mmc),
		 "BH201: tuned, phases %d and %d, good %#x\n", sela, selb,
		 mode->tx_history);
	return true;
}

static u32 bh201_data_errors(struct sdhci_msm_bh201 *bh)
{
	return bh->host->mmc->err_stats[MMC_ERR_DAT_CRC] +
		bh->host->mmc->err_stats[MMC_ERR_DAT_TIMEOUT];
}

/* Count the errors of the card, not those of the tuning */
static void bh201_count_errors(struct sdhci_msm_bh201 *bh)
{
	u32 errors = bh201_data_errors(bh);

	if (errors > bh->data_errors_seen)
		bh->data_errors += errors - bh->data_errors_seen;
	bh->data_errors_seen = errors;
}

static void bh201_slow_down(struct sdhci_msm_bh201 *bh)
{
	struct mmc_host *mmc = bh->host->mmc;

	if (mmc->caps & MMC_CAP_UHS_SDR104) {
		mmc->caps &= ~BH201_FAST_CAPS;
		dev_warn(mmc_dev(mmc), "BH201: SDR104 fails, trying SDR50\n");
	} else if (mmc->caps & BH201_UHS_CAPS) {
		mmc->caps &= ~BH201_UHS_CAPS;
		dev_warn(mmc_dev(mmc), "BH201: UHS fails, using high speed\n");
	}
	bh->failures = 0;
	bh->data_errors = 0;
	bh201_reset_tuning(bh);
}

int sdhci_msm_bh201_execute_tuning(struct sdhci_host *host, u32 opcode)
{
	struct sdhci_pltfm_host *pltfm_host = sdhci_priv(host);
	struct sdhci_msm_host *msm_host = pltfm_host->priv;
	struct sdhci_msm_bh201 *bh = msm_host->bh201;
	int err;

	if (host->clock < 100000000 || msm_host->tuning_in_progress)
		return 0;

	msm_host->tuning_in_progress = true;
	bh201_count_errors(bh);
	if (bh->tuned) {
		err = bh201_host_tuning(bh);
		if (err)
			bh201_forget_phases(bh);
	} else {
		err = bh201_output_tuning(bh) ? 0 : -EIO;
	}
	bh->data_errors_seen = bh201_data_errors(bh);
	msm_host->tuning_in_progress = false;

	if (!err)
		bh->failures = 0;
	else if (++bh->failures >= BH201_MAX_FAILURES)
		bh201_slow_down(bh);
	return err;
}

/* Write a configuration to the bridge while the card is in standby */
static void bh201_load_cfg(struct sdhci_msm_bh201 *bh, struct mmc_card *card,
			   const u32 *cfg)
{
	struct mmc_host *mmc = bh->host->mmc;
	int i;

	for (i = 0; i < 3; i++) {
		struct mmc_command cmd = {};

		if (i == 1) {
			mmc->ios.bus_width = MMC_BUS_WIDTH_4;
			mmc->ops->set_ios(mmc, &mmc->ios);
		} else if (i == 2) {
			bh201_reset_lines(bh);
		}
		cmd.opcode = MMC_SEND_CSD;
		cmd.arg = card->rca << 16;
		cmd.flags = MMC_RSP_R2 | MMC_CMD_AC;
		bh201_send_cmd(bh, &cmd, 3);
	}

	bh201_deselect(bh);
	memset(bh->buf, 0, BH201_BLOCK);
	memcpy(bh->buf, cfg, BH201_CFG_WORDS * sizeof(*cfg));
	bh201_transfer(bh, true);
	bh201_deselect(bh);

	mmc->ios.bus_width = MMC_BUS_WIDTH_1;
	mmc->ops->set_ios(mmc, &mmc->ios);
}

/* Called by the MMC core when the card has its address, before CMD7 */
static void sdhci_msm_bh201_load(struct mmc_host *mmc, struct mmc_card *card)
{
	struct sdhci_msm_bh201 *bh = to_bh201(mmc_priv(mmc));
	u32 cfg[BH201_CFG_WORDS];

	bh201_count_errors(bh);
	if (bh->data_errors >= BH201_MAX_DATA_ERRORS)
		bh201_slow_down(bh);
	bh->data_errors = 0;

	memcpy(cfg, bh201_default_cfg, sizeof(cfg));
	if (bh->new_dll_voltage) {
		bh201_reset_tuning(bh);
		cfg[8] = bh201_dll_voltage[bh->dll_voltage][0];
		cfg[9] = bh201_dll_voltage[bh->dll_voltage][1];
	}
	if (bh->new_drive_strength) {
		u32 strength = bh->new_drive_strength;

		bh201_reset_tuning(bh);
		cfg[15] &= 0x0f0fffff;
		cfg[15] |= strength << 28 | strength << 20;
	}

	bh201_deselect(bh);
	if (bh->keep_cfg) {
		bh201_load_cfg(bh, card, bh->cfg);
	} else if (!bh->tuned) {
		u32 inject[BH201_CFG_WORDS];

		memcpy(inject, bh201_default_cfg, sizeof(inject));
		inject[1] = 0x07364032;
		inject[11] = 0x57336200;
		inject[12] = 0x00725777;
		bh201_load_cfg(bh, card, inject);
		bh201_load_cfg(bh, card, cfg);
		memcpy(bh->cfg, cfg, sizeof(bh->cfg));
	}
	bh->data_errors_seen = bh201_data_errors(bh);
}

/* Bus power of the card. The bridge keeps its own power and configuration. */
void sdhci_msm_bh201_power(struct sdhci_host *host, bool on)
{
	struct sdhci_msm_bh201 *bh = to_bh201(host);

	if (!bh)
		return;

	bh->uhs_caps |= host->mmc->caps & BH201_UHS_CAPS;
	memset(bh->dll_voltage_tried, 0, sizeof(bh->dll_voltage_tried));
	if (!on && !mmc_gpio_get_cd(host->mmc)) {
		/* The next card starts at full speed */
		bh201_reset_tuning(bh);
		bh->failures = 0;
		bh->data_errors = 0;
		host->mmc->caps |= bh->uhs_caps;
	}
}

void sdhci_msm_bh201_irq(struct sdhci_host *host, u32 intmask)
{
	struct sdhci_msm_bh201 *bh = to_bh201(host);

	if (bh)
		bh->cmd_errors |= intmask & (SDHCI_INT_TIMEOUT |
					     SDHCI_INT_CRC |
					     SDHCI_INT_END_BIT |
					     SDHCI_INT_INDEX);
}

/* Before sdhci_add_host() */
int sdhci_msm_bh201_init(struct sdhci_host *host)
{
	struct sdhci_pltfm_host *pltfm_host = sdhci_priv(host);
	struct sdhci_msm_host *msm_host = pltfm_host->priv;
	struct device *dev = mmc_dev(host->mmc);
	struct sdhci_msm_bh201 *bh;

	bh = devm_kzalloc(dev, sizeof(*bh), GFP_KERNEL);
	if (!bh)
		return -ENOMEM;
	bh->buf = (u8 *)devm_get_free_pages(dev, GFP_KERNEL, 0);
	if (!bh->buf)
		return -ENOMEM;

	bh->host = host;
	memcpy(bh->cfg, bh201_default_cfg, sizeof(bh->cfg));
	bh->def_sela_100m = bh201_cfg_get(bh, &cfg_sela_100m);
	bh->def_sela_200m = bh201_cfg_get(bh, &cfg_sela_200m);
	bh201_reset_tuning(bh);
	host->mmc_host_ops.load_sd_bridge = sdhci_msm_bh201_load;
	msm_host->bh201 = bh;
	return 0;
}
