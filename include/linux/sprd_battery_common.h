/*
 * Copyright (C) 2012 Spreadtrum Communications Inc.
 *
 * This software is licensed under the terms of the GNU General Public
 * License version 2, as published by the Free Software Foundation, and
 * may be copied, distributed, and modified under those terms.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */
#include <linux/types.h>
#include <linux/power_supply.h>

struct sprdbat_table_data {
	int x;
	int y;
};

struct sprd_battery_platform_data {
	uint32_t chg_end_vol_h;	
	uint32_t chg_end_vol_l;
	uint32_t chg_end_vol_pure;
	uint32_t chg_bat_safety_vol;
	uint32_t rechg_vol;
	uint32_t adp_cdp_cur;
	uint32_t adp_dcp_cur;
	uint32_t adp_sdp_cur;
	uint32_t ovp_stop;	
	uint32_t ovp_restart;
	uint32_t chg_timeout;
	uint32_t chgtimeout_show_full;	
	uint32_t chg_rechg_timeout;
	uint32_t chg_cv_timeout;	
	uint32_t chg_eoc_level;
	uint32_t cccv_default;
	int chg_end_cur;
	int otp_high_stop;	
	int otp_high_restart;
	int otp_low_stop;
	int otp_low_restart;
	uint32_t chg_polling_time;
	uint32_t chg_polling_time_fast;
	uint32_t bat_polling_time;
	uint32_t bat_polling_time_fast;
	uint32_t bat_polling_time_sleep;	
	uint32_t cap_one_per_time;
	uint32_t cap_one_per_time_fast;	
	int cap_valid_range_poweron;

	
	int temp_support;	
	int temp_adc_ch;
	int temp_adc_scale;
	int temp_adc_sample_cnt;	
	int temp_table_mode;	
	struct sprdbat_table_data *temp_tab;	
	int temp_tab_size;

	
	int id_support;
	int id_adc_ch;
	int id_adc_scale;
	int id_adc_sample_cnt;
	
	
	uint32_t gpio_vchg_detect;
	uint32_t gpio_vbat_detect;	
	uint32_t gpio_cv_state;
	uint32_t gpio_vchg_ovi;
	uint32_t gpio_chg_en;	
	uint32_t irq_chg_timer;
	uint32_t irq_fgu;
	uint32_t chg_reg_base;
	uint32_t fgu_reg_base;

	
	uint32_t fgu_mode;	
	uint32_t alm_soc;	
	uint32_t alm_vol;	
	uint32_t soft_vbat_uvlo;	
	uint32_t soft_vbat_ovp;	
	int rint;		
	int cnom;		
	int rsense_real;	
	int rsense_spec;	
	uint32_t relax_current;	
	int fgu_cal_ajust;	
	int qmax_update_period;	
	struct sprdbat_table_data *cnom_temp_tab;	
	int cnom_temp_tab_size;
	struct sprdbat_table_data *rint_temp_tab;	
	int rint_temp_tab_size;
	struct sprdbat_table_data *ocv_tab;	
	int ocv_tab_size;
	void *ext_data;		
};
