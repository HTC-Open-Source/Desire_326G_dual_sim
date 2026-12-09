
/********************************************************************************
 *                                                                           								*
 *					Focaltech Systems (R)										*
 *                                                                           								*
 *                               All Rights Reserved                     							*
 *                                                                        								*
 *  THIS WORK CONTAINS TRADE SECRET AND PROPRIETARY INFORMATION WHICH IS      	*
 *  THE PROPERTY OF MENTOR GRAPHICS CORPORATION OR ITS LICENSORS AND IS       	*
 *  SUBJECT TO LICENSE TERMS.                               				    				*
 *                                                                           								*
 *******************************************************************************/
 

#ifndef __MSG2133_LINUX_H
#define __MSG2133_LINUX_H

#define TS_RESET_PIN   68
#define TS_IRQ_PIN   69

#define MSG21XX_TS_DEVICE	   	    "msg2133_ts"
#define MSG2133_TS_ADDR			0x26

struct msg_ts_platform_data{
	int irq_gpio_number;
	int reset_gpio_number;
	const char *vdd_name;
};

#endif 

