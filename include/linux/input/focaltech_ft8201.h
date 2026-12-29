/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Hooks between the Lenovo FocalTech FT8201 touch driver and the
 * display/audio drivers of the Lenovo Tab M10 (TB-X605F).
 *
 * In the Lenovo 3.18 release these were direct accesses to fts_data,
 * gesture_enable and headset_flag from mdss_dsi_panel.c, mdss_io_util.c
 * and wcd-mbhc-v2.c. The stubs keep those callers building when the
 * driver is not enabled.
 */
#ifndef _LINUX_INPUT_FOCALTECH_FT8201_H
#define _LINUX_INPUT_FOCALTECH_FT8201_H

#include <linux/types.h>

#ifdef CONFIG_TOUCHSCREEN_FTS_FT8201
/*
 * Drive the touch reset line during the panel reset sequence.
 * step is the index in qcom,mdss-dsi-reset-sequence (1 = first delay,
 * 3 = second delay); delay_us is the delay of that step.
 */
void fts_ft8201_panel_reset_step(int step, unsigned int delay_us);
/* The panel supplies go off, and the touch part of the chip with them. */
void fts_ft8201_panel_off(void);
/* True when wake gestures need the panel supplies kept on in suspend. */
bool fts_ft8201_gesture_keeps_power(void);
/* Headset plug state: the firmware switches its noise mode (reg 0x90). */
void fts_ft8201_headset_notify(bool plugged);
#else
static inline void fts_ft8201_panel_reset_step(int step,
					       unsigned int delay_us) { }
static inline void fts_ft8201_panel_off(void) { }
static inline bool fts_ft8201_gesture_keeps_power(void) { return false; }
static inline void fts_ft8201_headset_notify(bool plugged) { }
#endif

#endif /* _LINUX_INPUT_FOCALTECH_FT8201_H */
