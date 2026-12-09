/******************************************************************************
 *
 *	Copyright(c) O2Micro, 2012. All rights reserved.
 *
 *	Description:
 *		this is header file for OZ8806 register definition 
 *
 *****************************************************************************/

 #ifndef _OZ8806_REGDEF_H_
 #define _OZ8806_REGDEF_H_




#define	OZ8806_OP_IDREV				0X00	
#define	CHIP_ID_MASK				0xF8		
#define CHIP_VER_MASK				0x07		

#define OZ8806_OP_VD23				0x03	

#define OZ8806_OP_I2CCONFIG			0x04	
#define	I2C_ADDRESS_MASK			0x0E		

#define OZ8806_OP_PEC_CTRL			0x08	
#define	PEC_EN						0x04		

#define	OZ8806_OP_CTRL				0x09	
#define	SOFT_RESET					0x80		
#define SLEEP_MODE					0x40		
#define SLEEP_OCV_EN				0x20
#define	CHARGE_ON					0x10
#define	VME_SEL						0x0c
#define	CHG_SEL						0x02
#define	BI_STATUS					0x01


#define	OZ8806_OP_VOLT_OFFSET		0X0A	
#define VOLT_OFFSET_MASK			0xFC		

#define OZ8806_OP_BATTERY_ID		0x0B	            
                                                       
#define OZ8806_OP_CELL_TEMP		0x0C	
#define CELL_TEMP_MASK				0x0FFF

#define OZ8806_OP_CELL_TEMP_HIGH	0x0D	
                                                       
#define OZ8806_OP_CELL_VOLT		0x0E	
#define CELL_VOLT_MASK				0x0FFF

#define OZ8806_OP_CELL_VOLT_HIGH	0x0f	
                                                       
#define OZ8806_OP_OCV_LOW			0x10	
#define OCV_LOW_MASK				0xF0
#define	SLEEP_OCV_FLAG				0X02
#define	POWER_OCV_FLAG				0X01

#define OZ8806_OP_OCV_HIGH			0x11	

#define OZ8806_OP_CURRENT		0x12	


#define OZ8806_OP_CAR			0x14	

#define OZ8806_OP_BOARD_OFFSET  0x18


	




#endif

