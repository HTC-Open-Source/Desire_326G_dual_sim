/*****************************************************************************
* Copyright(c) O2Micro, 2013. All rights reserved.
*	
* O2Micro OZ8806 battery gauge driver
* File: parameter.h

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

#ifndef _PARAMETER_H_
#define _PARAMETER_H_

#include "table.h"


#define MUTEX_TIMEOUT           5000
#define MYDRIVER				"oz8806"  
#define OZ8806Addr				0x2F

#define DISCH_CURRENT_TH    -10


#define TEMPERATURE_DATA_NUM 43

#define	num_0      	0
#define num_1		1		
#define num_32768  	32768
#define num_5		5
#define num_0x2c	0x2c
#define num_0x40    0x40
#define num_0x20    0x20
#define num_1000    1000
#define num_50      50
#define num_100     100
#define num_10      10
#define num_7       7
#define num_2       2
#define num_1000    1000
#define num_0x2f    0x2f
#define num_0x28    0x28
#define num_0x07	0x07
#define num_6		6
#define num_10		10
#define num_20		20
#define num_9		9
#define num_95		95
#define num_0x4c	0x4c
#define num_0x40	0x40
#define num_3		3
#define num_99		99
#define num_15		15
#define num_25		25
#define num_0x80	0x80


 

typedef struct	 tag_config_data {
	int32_t		fRsense;		
	int32_t     temp_pull_up;  
	int32_t     temp_ref_voltage; 
	int32_t		dbCARLSB;		
	int32_t		dbCurrLSB;		
	int32_t		fVoltLSB;		

	int32_t		design_capacity;	
 	int32_t		charge_cv_voltage;	
	int32_t		charge_end_current;	
	int32_t		discharge_end_voltage;	
	int32_t     board_offset;			
	uint8_t         debug;                                          

}config_data_t;


typedef struct	 tag_parameter_data {
	int32_t            	 	ocv_data_num;
	int32_t              	cell_temp_num;
	one_latitude_data_t  	*ocv;
	one_latitude_data_t	 	*temperature;
	config_data_t 		 	*config;
		
	struct i2c_client 	 	*client;
	
	uint8_t 	  			charge_pursue_step;		
 	uint8_t  				discharge_pursue_step;		
	uint8_t  				discharge_pursue_th;	
	uint8_t             	wait_method;

}parameter_data_t;


typedef struct tag_bmu {
	int32_t		Battery_ok;	
	int32_t		fRC;			
	int32_t		fRSOC;			
	int32_t		fVolt;			
	int32_t		fCurr;			
	int32_t		fPrevCurr;		
	int32_t		fOCVVolt;		
	int32_t		fCellTemp;		
	int32_t	    fRCPrev;
	int32_t		sCaMAH;			
	int32_t     i2c_error_times;
}bmu_data_t;

typedef struct tag_gas_gauge {
	
	int32_t  overflow_data;
	uint8_t  discharge_end;
 	uint8_t  charge_end;
	uint8_t  charge_fcc_update;
 	uint8_t  discharge_fcc_update;

	int32_t  sCtMAH ;    
	int32_t  fcc_data;
	int32_t  discharge_sCtMAH ;
	uint8_t  charge_wait_times;
	uint8_t  discharge_wait_times;
	uint8_t  charge_count;
	uint8_t  discharge_count;
	uint32_t bmu_tick;
	uint32_t charge_tick;

	uint8_t charge_table_num;
	uint8_t rc_x_num;
	uint8_t rc_y_num;
	uint8_t rc_z_num;

    uint8_t  charge_strategy; 
	int32_t  charge_sCaUAH;
	int32_t  charge_ratio;  
 	uint8_t  charge_table_flag;
	int32_t  charge_end_current_th2;
	uint32_t charge_max_ratio;

	uint8_t discharge_strategy;
	int32_t discharge_sCaUAH;
	int32_t discharge_ratio;  
	uint8_t discharge_table_flag;
	int32_t	discharge_current_th;
	uint32_t discharge_max_ratio;

	int32_t dsg_end_voltage_hi;
	int32_t dsg_end_voltage_th1;
	int32_t dsg_end_voltage_th2;
	uint8_t dsg_count_2;

	uint8_t ocv_flag;

	uint8_t  vbus_ok;

	uint8_t charge_full;
	int32_t ri;
	
}gas_gauge_t;

extern bmu_data_t *batt_info;
extern gas_gauge_t	*gas_gauge;
extern parameter_data_t parameter_customer;
extern unsigned long kernel_memaddr;

extern one_latitude_data_t ocv_data[OCV_DATA_NUM];
extern int	XAxisElement[XAxis];
extern int  YAxisElement[YAxis];
extern int	ZAxisElement[ZAxis];
extern int	RCtable[YAxis*ZAxis][XAxis];
extern one_latitude_data_t	charge_data[CHARGE_DATA_NUM];

extern one_latitude_data_t ocv_data_tianyu[OCV_DATA_NUM];
extern int	XAxisElement_tianyu[XAxis];
extern int  YAxisElement_tianyu[YAxis];
extern int	ZAxisElement_tianyu[ZAxis];
extern int	RCtable_tianyu[YAxis*ZAxis][XAxis];
extern one_latitude_data_t	charge_data_tianyu[CHARGE_DATA_NUM];

extern one_latitude_data_t			cell_temp_data[TEMPERATURE_DATA_NUM];


extern uint8_t charger_finish;
extern char *battery_version;
extern u8 bmu_init_ok;


extern char * BATT_CAPACITY;
extern char * BATT_FCC;
extern char * OCV_FLAG;
extern char * BATT_OFFSET;
extern char * CM_PATH;


extern void bmu_init_chip(parameter_data_t *paramter_data);
extern void bmu_wake_up_chip(void);
extern void bmu_power_down_chip(void);
extern void bmu_polling_loop(void);
extern void bmu_init_parameter(struct i2c_client *client);
extern void bmu_init_gg(void);

#endif














