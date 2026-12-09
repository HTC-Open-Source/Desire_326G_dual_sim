/*****************************************************************************
* Copyright(c) O2Micro, 2013. All rights reserved.
*	
* O2Micro OZ8806 battery gauge driver
* File: seaelf_charger.c

* Author: Eason.yuan
* $Source: /data/code/CVS
* $Revision:  $
*
* This program is free software and can be edistributed and/or modify
* it under the terms of the GNU General Public License version 2 as
* published by the Free Software Foundation.
*	
* This Source Code Reference Design for O2MICRO OZ8806 access (\u201cReference Design\u201d) 
* is sole for the use of PRODUCT INTEGRATION REFERENCE ONLY, and contains confidential 
* and privileged information of O2Micro International Limited. O2Micro shall have no 
* liability to any PARTY FOR THE RELIABILITY, SERVICEABILITY FOR THE RESULT OF PRODUCT 
* INTEGRATION, or results from: (i) any modification or attempted modification of the 
* Reference Design by any party, or (ii) the combination, operation or use of the 
* Reference Design with non-O2Micro Reference Design.
*****************************************************************************/



#include <linux/device.h>
#include <linux/jiffies.h>
#include <linux/delay.h>
#include <mach/gpio.h>
#include <linux/interrupt.h>
#include <linux/pm.h>
#include <linux/platform_device.h>
#include <linux/gpio.h>

#include "seaelf_charger.h"
#include "parameter.h"

#include <asm/gpio.h>
#include <asm/irq.h>
#include <asm/io.h>
#include <mach/i2c-sprd.h>

#define VERSION		   "2013.12.02/4.00.03"	

#define DEBUG_LOG   		1
#define IR_COMPENSATION		0

#define GPIO_SUSPEND		95

#define	RETRY_CNT	2

static void seaelf_get_setting_data(void);

struct seaelf_platform_data  seaelf_pdata_default = {
        .max_charger_currentmA = 1200,
        .max_charger_voltagemV = 4350,
        .termination_currentmA = 80,
		.T34_charger_voltagemV = 4350,    
		.T45_charger_voltagemV = 4350,    
		.wakeup_voltagemV = 2500,
		.wakeup_currentmA = 250,
		.recharge_voltagemV = 150,
		.min_vsys_voltagemV = 3600,    
		.vbus_limit_currentmA = 900,
		.max_cc_charge_time = 0, 
		.max_wakeup_charge_time = 0, 
		.rthm_10k = 0,			
		.inpedance = 50,
};

struct seaelf_charger_info *charger_info;
int seaelf_init(void);
int seaelf_set_vbus_current(int ilmt_ma);
void o2_charger_start_type(int type);
int o2_get_charger_stat(void);

struct sprd_ext_ic_operations sprd_extic_op ={
	.ic_init = seaelf_init,
	.charge_start_ext = o2_charger_start_type,
	.charge_stop_ext = o2_stop_charge,
	.get_charging_status = o2_get_charger_stat,
};

 struct sprd_ext_ic_operations *sprd_get_ext_ic_ops(void){
	return &sprd_extic_op;
}


extern uint8_t temp_error_flag;
extern uint8_t overheat_stop_charge;
extern uint8_t overheat;
extern int boot_mode;

 int32_t seaelf_read_byte(uint8_t index, uint8_t *dat)
{
	int32_t ret;
	uint8_t i;
	
	

	for(i = 0; i < RETRY_CNT; i++){
		ret = i2c_smbus_read_byte_data(charger_info->client, index);
		if(ret >= 0) break;
	}
	if(i >= RETRY_CNT)
	{
		return ret;
	} 
	*dat = (uint8_t)ret;

	return ret;
}


 int32_t seaelf_write_byte(uint8_t index, uint8_t dat)
{
	int32_t ret;
	uint8_t i;
	
	for(i = 0; i < RETRY_CNT; i++){
		ret = i2c_smbus_write_byte_data(charger_info->client, index,dat);
		if(ret >= 0) break;
	}
	if(i >= RETRY_CNT)
	{
		return ret;
	}

	return ret;
}

static int seaelf_set_min_vsys(int min_vsys_mv)
{
	int ret = 0;
	u8 data = 0;
	u8 vsys_val = 0; 
	if (min_vsys_mv < 1800)
		min_vsys_mv = 1800;		
	if (min_vsys_mv > 3600)
		min_vsys_mv = 3600;		
	vsys_val = min_vsys_mv / VSYS_VOLT_STEP;	

	ret = seaelf_read_byte(REG_MIN_VSYS_VOLTAGE,&data);
	if (ret < 0)
		return ret;
	if (data != vsys_val) 
		ret = seaelf_write_byte(REG_MIN_VSYS_VOLTAGE,vsys_val);
	return ret;
	
}

int seaelf_set_chg_volt(int chgvolt_mv)
{
	int ret = 0;
	u8 data = 0;
	u8 chg_volt = 0; 
	if (chgvolt_mv < 4000)
		chgvolt_mv = 4000;		
	if (chgvolt_mv > 4400)
		chgvolt_mv = 4400;		
	chg_volt = chgvolt_mv / CHG_VOLT_STEP;	

	ret = seaelf_read_byte(REG_CHARGER_VOLTAGE, &data);
	if (ret < 0)
		return ret;
	if (data != chg_volt) 
		ret = seaelf_write_byte(REG_CHARGER_VOLTAGE, chg_volt);	
	return ret;
	
}

static int seaelf_set_t34_cv(int chgvolt_mv)
{
	int ret = 0;
	u8 data = 0;
	u8 chg_volt = 0; 
	if (chgvolt_mv < 4000)
		chgvolt_mv = 4000;		
	if (chgvolt_mv > 4400)
		chgvolt_mv = 4400;		
	chg_volt = chgvolt_mv / CHG_VOLT_STEP;	

	ret = seaelf_read_byte(REG_T34_CHG_VOLTAGE, &data);
	if (ret < 0)
		return ret;
	if (data != chg_volt) 
		ret = seaelf_write_byte(REG_T34_CHG_VOLTAGE, chg_volt);
		
	return ret;
	 
	
}

static int seaelf_set_t45_cv(int chgvolt_mv)
{
	int ret = 0;
	u8 data = 0;
	u8 chg_volt = 0; 
	if (chgvolt_mv < 4000)
		chgvolt_mv = 4000;		
	if (chgvolt_mv > 4400)
		chgvolt_mv = 4400;		
	chg_volt = chgvolt_mv / CHG_VOLT_STEP;	

	ret = seaelf_read_byte(REG_T45_CHG_VOLTAGE, &data);
	if (ret < 0)
		return ret;
	if (data != chg_volt) 
		ret = seaelf_write_byte(REG_T45_CHG_VOLTAGE, chg_volt);
	return ret;
}

static int seaelf_set_wakeup_volt(int wakeup_mv)
{
	int ret = 0;
	u8 data = 0;
	u8 wak_volt = 0; 
	if (wakeup_mv < 1500)
		wakeup_mv = 1500;		
	if (wakeup_mv > 3000)
		wakeup_mv = 3000;		
	wak_volt = wakeup_mv / WK_VOLT_STEP;	

	ret = seaelf_read_byte(REG_WAKEUP_VOLTAGE, &data);
	if (ret < 0)
		return ret;
	if (data != wak_volt) 
		ret = seaelf_write_byte(REG_WAKEUP_VOLTAGE, wak_volt);	
	return ret;
}


static int seaelf_set_eoc_current(int eoc_ma)
{
	int ret = 0;
	u8 data = 0;
	u8 eoc_curr = 0; 
	if (eoc_ma <= 0)
		eoc_curr = 0;		
	
		
		
	

	eoc_curr = eoc_ma / EOC_CURRT_STEP;	

	ret = seaelf_read_byte(REG_END_CHARGE_CURRENT, &data);
	if (ret < 0)
		return ret;
	if (data != eoc_curr) 
		ret = seaelf_write_byte(REG_END_CHARGE_CURRENT, eoc_curr);	
	return ret;
}

int seaelf_set_vbus_current(int ilmt_ma)
{
	int ret = 0;
	u8 data = 0;
	u8 input_curr = 0;

	input_curr = ilmt_ma / VBUS_ILMT_STEP;	

	ret = seaelf_read_byte(REG_VBUS_LIMIT_CURRENT, &data);
	if (ret < 0)
		return ret;

	if (data == input_curr) 
		return 0;

	ret = seaelf_write_byte(REG_VBUS_LIMIT_CURRENT, input_curr);
	if (ret < 0)
		return ret;

	ret = seaelf_read_byte(REG_VBUS_LIMIT_CURRENT, &data);
	if (ret < 0)
		return ret;

	if (input_curr == data)
		charger_info->vbus_current = data * VBUS_ILMT_STEP;	

	return ret;
}


static int seaelf_set_rechg_hystersis(int hyst_mv)
{
	int ret = 0;
	u8 data = 0;
	u8 rechg = 0; 

	if (hyst_mv == 0)
		rechg = 0;				
	else if (hyst_mv > 200)
		hyst_mv = 200;			
	else if (hyst_mv < 50)
		hyst_mv = 50;			

	rechg = hyst_mv / RECHG_VOLT_STEP;	

	ret = seaelf_read_byte(REG_RECHARGE_HYSTERESIS, &data);
	if (ret < 0)
		return ret;
	if (data != rechg) 
		ret = seaelf_write_byte(REG_RECHARGE_HYSTERESIS, rechg);	
	return ret;
}


int seaelf_set_charger_current(int chg_ma)
{
	int ret = 0;
	u8 data = 0;
	u8 chg_curr = 0; 

	chg_curr = chg_ma / CHG_CURRT_STEP;	

	ret = seaelf_read_byte(REG_CHARGE_CURRENT, &data);
	if (ret < 0)
		return ret;
	if (data != chg_curr) 
		ret = seaelf_write_byte(REG_CHARGE_CURRENT, chg_curr);	

	return ret;
}


static int seaelf_set_wakeup_current(int wak_ma)
{
	int ret = 0;
	u8 data = 0;
	u8 wak_curr = 0; 
	if (wak_ma < 50)
		wak_ma = 50;		
	if (wak_ma > 200)
		wak_ma = 200;		
	wak_curr = wak_ma / WK_CURRT_STEP;	

	ret = seaelf_read_byte(REG_WAKEUP_CURRENT, &data);
	if (ret < 0)
		return ret;
	if (data != wak_curr) 
		ret = seaelf_write_byte(REG_WAKEUP_CURRENT, wak_curr);
	return ret;
}


static int seaelf_set_safety_cc_timer(int tmin)
{
	int ret = 0;
	u8 data = 0;
	u8 tval = 0; 

	if (tmin == 0) {	
		tval = 0;
	}
	else if (tmin == 120) {	
		tval = CC_TIMER_120MIN;
	}
	else if (tmin == 180) {	
		tval = CC_TIMER_180MIN;
	}
	else if (tmin == 240) {	
		tval = CC_TIMER_240MIN;
	}
	else if (tmin == 300) {	
		tval = CC_TIMER_300MIN;
	}
	else {				
		tval = CC_TIMER_180MIN;	
	}

	ret = seaelf_read_byte(REG_SAFETY_TIMER, &data);
	if (ret < 0)
		return ret;

	if ((data & CC_TIMER_MASK) != tval) 
	{
		data &= WAKEUP_TIMER_MASK;	
		data |= tval;				
		ret = seaelf_write_byte(REG_SAFETY_TIMER, data);	
	}
	return ret;
}

static int seaelf_set_safety_wk_timer( int tmin)
{
	int ret = 0;
	u8 data = 0;
	u8 tval = 0; 

	if (tmin == 0) {	
		tval = 0;
	}
	else if (tmin == 15) {	
		tval = WK_TIMER_15MIN;
	}
	else if (tmin == 30) {	
		tval = WK_TIMER_30MIN;
	}
	else if (tmin == 45) {	
		tval = WK_TIMER_45MIN;
	}
	else if (tmin == 60) {	
		tval = WK_TIMER_60MIN;
	}
	else {				
		tval = WK_TIMER_30MIN;	
	}

	ret = seaelf_read_byte(REG_SAFETY_TIMER, &data);
	if (ret < 0)
		return ret;

	if ((data & WAKEUP_TIMER_MASK) != tval) 
	{
		data &= CC_TIMER_MASK;		
		data |= tval;				
		ret = seaelf_write_byte(REG_SAFETY_TIMER, data);		
	} 
	return ret;
}



static int stat_last = 0;
int o2_get_charger_stat(void)
{
	int state = 0;
	state = seaelf_get_charging_status(charger_info);
	if ((state == 0) || (state ==1) ||(state == 2) || (state ==3))
			stat_last = state;
			
	
	
	
	return stat_last;
}


void ir_compensation(void)
{
	
	
	if(temp_error_flag || overheat_stop_charge)
		return;
	
	if(batt_info->fVolt <= 4325)
	{
		seaelf_set_eoc_current(80);
		seaelf_set_chg_volt(4400);
		seaelf_set_rechg_hystersis(150);
		charger_info->chg_full = 0;
	}
	if(((batt_info->fVolt >= 4360)&&(batt_info->fCurr < 100)&&(batt_info->fCurr > 10))
	 || ((batt_info->fVolt >= 4370)&&(batt_info->fCurr < 160)&&(batt_info->fCurr > 10)))
	{
		if(batt_info->fRSOC >= 100)
		{
			seaelf_set_eoc_current(80);
			seaelf_set_chg_volt(4350);
			seaelf_set_rechg_hystersis(150);
		}
		
	}
	if((batt_info->fVolt >= 4400)&&(batt_info->fCurr < 200)&&(batt_info->fCurr > 10))
	{
		seaelf_set_chg_volt(4375);

	}
	
	
}


int seaelf_get_charging_status(struct seaelf_charger_info *charger)
{
	int ret = 0;
	u8 data_status = 0;
	u8 data_thm = 0;
	u8 i = 0;

	if (!charger)
		return -EINVAL;

	
	

	
	ret = seaelf_read_byte(REG_VBUS_STATUS, &data_status);
	if (ret < 0) {
		charger->vbus_ok = 0;
		pr_err("fail to get Vbus status\n");
		
		return ret;
	}
	
	charger->vsys_ovp = (data_status & VSYS_OVP_FLAG) ? 1 : 0;
	charger->vbus_ovp = (data_status & VBUS_OVP_FLAG) ? 1 : 0;
	charger->vbus_uvp = (data_status & VBUS_UVP_FLAG) ? 1 : 0;
	if (((!charger->vbus_ok) && (data_status & VBUS_OK_FLAG))
		|| ((charger->vbus_ok) && (!(data_status & VBUS_OK_FLAG))))
		charger->charger_changed = 1;
	charger->vbus_ok = (data_status & VBUS_OK_FLAG) ? 1 : 0;

	
	ret = seaelf_read_byte(REG_CHARGER_STATUS, &data_status);
	if (ret < 0) {
		pr_err("%s: fail to get Charger status\n", __func__);
		
		return ret; 
	}
	charger->initial_state = (data_status & CHARGER_INIT) ? 1 : 0;
	charger->in_wakeup_state = (data_status & IN_WAKEUP_STATE) ? 1 : 0;
	charger->in_cc_state = (data_status & IN_CC_STATE) ? 1 : 0;
	charger->in_cv_state = (data_status & IN_CV_STATE) ? 1 : 0;
	charger->chg_full = (data_status & CHARGE_FULL_STATE) ? 1 : 0;
	charger->cc_timeout = (data_status & CC_TIMER_FLAG) ? 1 : 0;
	charger->wak_timeout = (data_status & WK_TIMER_FLAG) ? 1 : 0;

	
	if((gas_gauge) && (batt_info) && bmu_init_ok)
	{
		ir_compensation();
		gas_gauge->charge_full = charger->chg_full;
		
	}
	
	

	 seaelf_get_setting_data();
 
	
	ret = seaelf_read_byte(REG_THM_STATUS, &data_thm);
	if (ret < 0) {
		pr_err("%s: fail to get Thermal status\n", __func__);
		
		return ret; 
	}
	if (!data_thm)
		charger->thermal_status = THM_DISABLE;
	else {
		for (i = 0; i < 7; i ++) {
			if (data_thm & (1 << i))
				charger->thermal_status = i + 1;
		}
	}

	#if DEBUG_LOG
	printk("data_thm is %d  return success\n", data_thm);
	#endif 
	


	if(charger->vsys_ovp || charger->vbus_ovp || charger->vbus_uvp )
	{
		#if DEBUG_LOG
		printk("%s charger  is error \n", __func__);
		#endif 
		return 0x03;
	
	}
		
	
	if(charger->initial_state )
	{

		#if DEBUG_LOG
		printk("%s charger->vbus_ok is %d \n", __func__,charger->vbus_ok);
		#endif 
		
		return 0;

	}
	else if(charger->in_cc_state  || charger->in_cv_state ||charger->in_wakeup_state)
	{
		#if DEBUG_LOG
		printk("%s charger  in charge state\n", __func__);
		#endif 
		return 0x01;
	
	}
	else if (charger->chg_full)
	{
		#if DEBUG_LOG
		printk("%s charger  is full \n", __func__);
		#endif 
		return 0x02;
	}
	else if(charger->cc_timeout || charger->wak_timeout)
	{
		#if DEBUG_LOG
		printk("%s charger  is error: cc_timeout, wak_timeout\n", __func__);
		#endif 
		return 0x03;
	}
	else 
	{
		#if DEBUG_LOG
		printk("%s Unknown charge state!!\n", __func__);
		#endif 
		return 0;
	}
	
	return ret;
}

static void seaelf_get_setting_data(void)
{
	int ret = 0;
	uint8_t data;
	uint8_t i;
	
	if (!charger_info->client)
		return;

	

	ret = seaelf_read_byte(REG_CHARGER_VOLTAGE, &data);
	charger_info->chg_volt = data * CHG_VOLT_STEP;	

	ret = seaelf_read_byte(REG_VBUS_LIMIT_CURRENT, &data);
	charger_info->vbus_current = data * VBUS_ILMT_STEP;	

	ret = seaelf_read_byte(REG_CHARGE_CURRENT, &data);
	charger_info->charger_current = data * CHG_CURRT_STEP;	

	ret = seaelf_read_byte(REG_END_CHARGE_CURRENT, &data);
	charger_info->eoc_current = data * EOC_CURRT_STEP;	

	#if 0
	{
		printk("----------------------------------------------------\n");
		printk("BBBB chg_volt  is %d\n",charger_info->chg_volt);
		printk("BBBB vbus_current  is %d\n",charger_info->vbus_current);
		printk("BBBB charge_current  is %d\n",charger_info->charger_current);
		printk("BBBB eoc_current  is %d\n",charger_info->eoc_current);
		printk("BBBB vbus_ovp  is %d\n",charger_info->vbus_ovp);
		printk("BBBB vbus_uvp  is %d\n",charger_info->vbus_uvp);
		printk("BBBB vsys_ovp  is %d\n",charger_info->vsys_ovp);

		printk("BBBB vbus_ovp  is %d\n",charger_info->vbus_ovp);
		printk("BBBB vbus_uvp  is %d\n",charger_info->vbus_uvp); 
		printk("BBBB cc_timeout  is %d\n",charger_info->cc_timeout);
		printk("BBBB wak_timeout  is %d\n",charger_info->wak_timeout);
		printk("BBBB chg_full  is %d\n",charger_info->chg_full);
		printk("BBBB in_cc_state  is %d\n",charger_info->in_cc_state);
		printk("BBBB in_cv_state  is %d\n",charger_info->in_cv_state);
		printk("BBBB initial_state  is %d\n",charger_info->initial_state);
		printk("BBBB in_wakeup_state  is %d\n",charger_info->in_wakeup_state);

		ret = seaelf_read_byte(REG_END_CHARGE_CURRENT, &data);
		printk("BBBB REG_END_CHARGE_CURRENT  is %d\n",data);

		ret = seaelf_read_byte(REG_SAFETY_TIMER, &data);
		printk("BBBB REG_SAFETY_TIMER  is %d\n",data);

		
		printk("----------------------------------------------------\n");
	}
	#endif

	#if DEBUG_LOG
	
	printk(KERN_INFO "## seaelf charger information ##\n"
		"chg_volt: %d, vbus_current: %d, charge_current: %d\n"
		"eoc_current: %d, vbus_ovp: %d, vbus_uvp: %d\n"
		"vsys_ovp: %d, vbus_ok: %d\n"
		"cc_timeout: %d, wak_timeout: %d, chg_full: %d\n"
		"in_cc_state: %d, in_cv_state: %d, initial_state: %d\n"
		"in_wakeup_state: %d\n",
		charger_info->chg_volt, charger_info->vbus_current,
		charger_info->charger_current,charger_info->eoc_current,
		charger_info->vbus_ovp, charger_info->vbus_uvp,
		charger_info->vsys_ovp,charger_info->vbus_ok, charger_info->cc_timeout,
		charger_info->wak_timeout, charger_info->chg_full,
		charger_info->in_cc_state, charger_info->in_cv_state,
		charger_info->initial_state,charger_info->in_wakeup_state);

		
		printk("All data register is :");
		for(i = 0;i < 6;i++)
		{
			ret = seaelf_read_byte(i, &data);
			printk("%x,",data);
		}
		
		for(i = 0x10;i < 0x14;i++)
		{
			ret = seaelf_read_byte(i, &data);
			printk("%x,",data);
		}

		ret = seaelf_read_byte(0x20, &data);
		printk("%x,",data);

		ret = seaelf_read_byte(0x30, &data);
		printk("%x,",data);


		for(i = 0x40;i < 0x43;i++)
		{
			ret = seaelf_read_byte(i, &data);
			printk("%x,",data);
		}
		printk("\n",data);

		
	#endif

	
}

int seaelf_init(void)
{
	struct seaelf_platform_data *pdata = NULL;
	int ret = 0;

	
	gpio_set_value(GPIO_SUSPEND, 0);

	pdata = &seaelf_pdata_default;
	
	
	
	
	
	
#if DEBUG_LOG
	printk("Platform data ILMT value: %d\n", pdata->vbus_limit_currentmA);

	printk("pdata->rthm_10k: %d\n", pdata->rthm_10k);
#endif

	
	ret = seaelf_write_byte(REG_CHARGER_CONTROL, pdata->rthm_10k);	
	if(ret < 0) {
		pr_err("pdata->rthm_10k 1 set error ret=%d\n", ret);
			
	}
	
	ret = seaelf_write_byte(REG_CHARGER_CONTROL, pdata->rthm_10k);	
	if(ret < 0) {
		pr_err("pdata->rthm_10k 2 set error ret=%d\n", ret);
			
	}
	

	
	
	
	ret = seaelf_set_chg_volt(pdata->max_charger_voltagemV);
	if(ret < 0)
		return -EINVAL;
	
	seaelf_set_safety_cc_timer(pdata->max_cc_charge_time);
	seaelf_set_safety_wk_timer(pdata->max_wakeup_charge_time);
	seaelf_set_rechg_hystersis(pdata->recharge_voltagemV);
	seaelf_set_t34_cv(pdata->T34_charger_voltagemV);
	seaelf_set_t45_cv(pdata->T45_charger_voltagemV);

	
	
	
	
	
	
	
	
	
	
	
	
	
	
	
	return ret;
}




void o2_start_ac_charge(void)
{
	struct seaelf_platform_data *pdata = NULL;
	int ret = 0;
	
	gpio_set_value(GPIO_SUSPEND, 0);
	pdata = &seaelf_pdata_default;
	
	
   

	
	ret = seaelf_set_chg_volt(pdata->max_charger_voltagemV);

	
	ret  = seaelf_set_vbus_current(pdata->vbus_limit_currentmA);
	printk("Platform data ILMT value: %d\n", pdata->vbus_limit_currentmA);
	
	
	
	

	
	
	ret = seaelf_set_eoc_current(80);
	
	seaelf_set_safety_cc_timer(pdata->max_cc_charge_time);
}


void o2_charger_start_type(int type)
{
	if(type){
		o2_start_ac_charge();
		if(!overheat)
		{
			
			seaelf_set_charger_current(seaelf_pdata_default.max_charger_currentmA);
			printk("set max_charger_currentmA : %d\n", seaelf_pdata_default.max_charger_currentmA);
		}
		else
		{
			seaelf_set_charger_current(0);
			printk(KERN_ERR"don't start charging for overhaeat\n");
		}
	}
	else{
		o2_start_usb_charge();
		if(!overheat)
		{
			
			seaelf_set_charger_current(1000);
			printk("max_charger_currentmA : %d\n", 1000);
		}
		else
		{
			seaelf_set_charger_current(0);
			printk(KERN_ERR"don't start charging for overhaeat\n");
		}
	}
}

void o2_start_usb_charge(void)
{
	struct seaelf_platform_data *pdata = NULL;

	int ret = 0;
	
	gpio_set_value(GPIO_SUSPEND, 0);
	
	pdata = &seaelf_pdata_default;
	
	ret = seaelf_set_chg_volt(pdata->max_charger_voltagemV);
	ret  = seaelf_set_vbus_current(500);
	printk("Platform data ILMT value: %d\n", 500);
	
	
	
	
	ret = seaelf_set_eoc_current(80);
	seaelf_set_safety_cc_timer(pdata->max_cc_charge_time);
}



void o2_stop_charge(void)
{
	int ret = 0;
	u8 data;
	printk("%s !!\n", __func__);
	
	ret = seaelf_set_charger_current(0);

	seaelf_read_byte(REG_CHARGE_CURRENT, &data);

	printk("cur_data=%d\n", data);

}


static int  seaelf_charger_probe(struct i2c_client *client,
									const struct i2c_device_id *id)
{
	struct seaelf_charger_info *charger;
	int ret = 0;

	printk("O2Micro SeaElf Driver Loading\n");

	charger = kzalloc(sizeof(*charger), GFP_KERNEL);
	if (!charger) {
		dev_err(&client->dev, "Can't alloc charger struct\n");
		return -ENOMEM;
	}
	
	charger_info = charger;
	
	charger->pdata = seaelf_pdata_default;
	charger->client = client;	
	charger->dev = &client->dev;
	
	ret = gpio_request(GPIO_SUSPEND, "suspend gpio");
	if (ret < 0) {
			printk("%s:failed to get gpio suspend.\n", __func__);
			
	}
	gpio_direction_output(GPIO_SUSPEND, 0);

	

	i2c_set_clientdata(client, charger);

	mutex_init(&charger->msg_lock);

	if (boot_mode == 1)
	{
		printk("off-mode charging\n");
		seaelf_set_charger_current(1000);
	}


	

	return 0;
}


static int  seaelf_charger_remove(struct i2c_client *client)
{
	struct seaelf_charger_info *charger = i2c_get_clientdata(client);
	printk("%s: SeaElf Charger Driver removed\n", __func__);
	kfree(charger);
	return 0;
}


static int seaelf_charger_suspend(struct device *dev)
{
	return 0;
}


static int seaelf_charger_resume(struct device *dev)
{
	gpio_set_value(GPIO_SUSPEND, 0);
	return 0;
}

static const struct i2c_device_id seaelf_i2c_ids[] = {
		{"seaelf-charger", 0},
		{}
}; 

MODULE_DEVICE_TABLE(i2c, seaelf_i2c_ids);

static const struct dev_pm_ops pm_ops = {
        .suspend        = seaelf_charger_suspend,
        .resume			= seaelf_charger_resume,
};

static struct i2c_driver seaelf_charger_driver = {
		.driver		= {
			.name 		= "seaelf-charger",
			.pm			= &pm_ops,
		},
		.probe		= seaelf_charger_probe,
		.remove		= seaelf_charger_remove,
		.id_table	= seaelf_i2c_ids,
};

static int __init seaelf_charger_init(void)
{
	printk("seaelf driver init\n");
	return i2c_add_driver(&seaelf_charger_driver);
}

static void __exit seaelf_charger_exit(void)
{
	printk("seaelf driver exit\n");
	i2c_del_driver(&seaelf_charger_driver);
}

module_init(seaelf_charger_init);
module_exit(seaelf_charger_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("O2Micro");
MODULE_DESCRIPTION("O2Micro SeaElf Charger Driver");
