/*****************************************************************************
* Copyright(c) O2Micro, 2013. All rights reserved.
*	
* O2Micro OZ8806 battery gauge driver
* File: parameter.c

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

#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/i2c.h>
#include <asm/memory.h>
#include "parameter.h"
#include "table.h"





extern int32_t res_divider_ratio;
extern uint8_t oz8806_cell_num;
extern int battery_type;


char *battery_version;

#ifdef USE_220K_PULLUP
one_latitude_data_t			cell_temp_data[TEMPERATURE_DATA_NUM] = {                                                                                                               
			{3243,   115}, {4973,  100}, {7808,  85},
			{9111,   80}, {10650,  75}, {12458,  70},
			{14571,  65}, {17040,  60}, {19890,  55},
			{20509,  54}, {21144,  53}, {21798,  52},
			{22464,  51}, {23152,  50},	{23854,  49},
			{24574,  48}, {25310,  47}, {26064,  46},
			{26836,  45}, {30929,  40}, {35387,  35},
			{40132,  30}, {54055,  25}, {50011,  20},
			{54865,  15}, {59436,  10}, {63623,   5},
			{67338,   0}, {70528,  -5}, {73186, -10},
			{75352, -15}, {75729, -16}, {76091, -17},
			{76434, -18}, {76759, -19}, {77070, -20},
			{77366, -21}, {77645, -22}, {77913, -23},
			{78164, -24}, {78402, -25}, {79043, -28},
			{79414, -30},
};

#else







one_latitude_data_t			cell_temp_data[TEMPERATURE_DATA_NUM] = {                                                                                                               
			{3347,	115}, {5223,  100}, {8443,   85},
			{9988,	 80}, {11868,  75}, {14157,  70},
			{16950,  65}, {20386,  60}, {24603,	 55}, 
			{24603,  54}, {26551,  53},	{27590,  52},
			{28666,  51}, {29795,  50}, {30969,  49},
			{32193,	 48}, {33468,  47}, {34800,  46},
			{36189,  45}, {44051,  40}, {53682,  35},
			{65416,  30}, {79599,  25}, {96484,  20},
			{116340, 15}, {139010, 10}, {164299,  5},
			{191591,  0}, {219885, -5}, {247970, -10},
			{274720, -15}, {279807, -16}, {284813, -17}, 
			{289670, -18}, {294400, -19}, {299031, -20},
			{303530, -21}, {307873, -22}, {312120, -23}, 
			{316201, -24}, {320133, -25}, {331092, -28},
			{337696, -30},
};

#endif




#ifdef USE_220K_PULLUP
config_data_t config_data = {20,220000,1800,5,781,250,2044,4350,150,3300,0,1}; 
#else
config_data_t config_data = {20,470000,1800,5,781,250,2044,4350,150,3300,0,1}; 
#endif

config_data_t config_data_tianyu = {20,470000,1800,5,781,250,2065,4350,150,3300,0,1}; 



	
parameter_data_t parameter_customer;

void bmu_init_parameter(struct i2c_client *client)
{
	parameter_customer.config = &config_data;
	parameter_customer.ocv = &ocv_data;
	parameter_customer.temperature = &cell_temp_data;
	parameter_customer.client = client;
	parameter_customer.ocv_data_num = OCV_DATA_NUM;
	parameter_customer.cell_temp_num = TEMPERATURE_DATA_NUM;
	parameter_customer.charge_pursue_step = 10;		
 	parameter_customer.discharge_pursue_step = 6;		
	parameter_customer.discharge_pursue_th = 10;
	parameter_customer.wait_method = 2;

	BATT_CAPACITY 	= "/productinfo/sCaMAH.dat";
	BATT_FCC 		= "/productinfo/fcc.dat";
	OCV_FLAG 		= "/productinfo/ocv_flag.dat";
	BATT_OFFSET 	= "/productinfo/offset.dat";
	




	


	
	

	
	
	
	
	
	
}


void bmu_init_gg(void)
{
	
	
	if (battery_type == 2)
	{
		printk("%s:battery is tianyu, init parameters\n", __func__);
#if 1
		memcpy(&config_data, &config_data_tianyu, sizeof(config_data_t) );

		memcpy(ocv_data, ocv_data_tianyu, sizeof(one_latitude_data_t)*OCV_DATA_NUM);

		memcpy(charge_data, charge_data_tianyu, sizeof(one_latitude_data_t)*CHARGE_DATA_NUM);

		memcpy(XAxisElement, XAxisElement_tianyu, sizeof(int32_t)*XAxis);

		memcpy(YAxisElement, YAxisElement_tianyu, sizeof(int32_t)*YAxis);

		memcpy(ZAxisElement, ZAxisElement_tianyu, sizeof(int32_t)*ZAxis);

		memcpy(RCtable, RCtable_tianyu, sizeof(int32_t)*YAxis*XAxis*ZAxis);

		
#endif

	}
	else if (battery_type == 1)
		printk("%s:battery is sunwada, init parameters\n", __func__);
	else if (battery_type == 0)
		printk("%s:invalid battery\n", __func__);

	gas_gauge->charge_table_num = CHARGE_DATA_NUM;
	gas_gauge->rc_x_num = XAxis;
	gas_gauge->rc_y_num = YAxis;
	gas_gauge->rc_z_num = ZAxis;

	gas_gauge->discharge_current_th = DISCH_CURRENT_TH;
	gas_gauge->ri = 150;

	
	

	
}










