/* drivers/video/sc8825/lcd_ili9806e_boe_mipi.c
 *
 * Support for ili9806e_boe mipi LCD device
 *
 * Copyright (C) 2010 Spreadtrum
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

#include <linux/kernel.h>
#include <linux/bug.h>
#include <linux/delay.h>
#include "../sprdfb_panel.h"

#define  LCD_DEBUG
#ifdef LCD_DEBUG
#define LCD_PRINT printk
#else
#define LCD_PRINT(...)
#endif

#define MAX_DATA   48

typedef struct LCM_Init_Code_tag {
	unsigned int tag;
	unsigned char data[MAX_DATA];
}LCM_Init_Code;

typedef struct LCM_force_cmd_code_tag{
	unsigned int datatype;
	LCM_Init_Code real_cmd_code;
}LCM_Force_Cmd_Code;

#define LCM_TAG_SHIFT 24
#define LCM_TAG_MASK  ((1 << 24) -1)
#define LCM_SEND(len) ((1 << LCM_TAG_SHIFT)| len)
#define LCM_SLEEP(ms) ((2 << LCM_TAG_SHIFT)| ms)

#define LCM_TAG_SEND  (1<< 0)
#define LCM_TAG_SLEEP (1 << 1)

static LCM_Init_Code init_data[] = {
	{LCM_SEND(8), {6, 0,0xFF,0xFF,0x98,0x06,0x04,0x01}},
	{LCM_SEND(2), {0X08,0x10}},                 
	{LCM_SEND(2), {0X21,0x01}},                 

	{LCM_SEND(2), {0X30,0x02}},                 
	{LCM_SEND(2), {0X31,0x02}},                 
	{LCM_SEND(2), {0X60,0x07}},                 

	{LCM_SEND(2), {0X61,0x06}},                 
	{LCM_SEND(2), {0X62,0x06}},                 
	{LCM_SEND(2), {0X63,0x04}},                 

	{LCM_SEND(2), {0X40,0x14}},                 
	{LCM_SEND(2), {0X41,0x44}},                 
	{LCM_SEND(2), {0X42,0x01}},                 
	{LCM_SEND(2), {0X43,0x89}},                 
	{LCM_SEND(2), {0X44,0x89}},                 
	{LCM_SEND(2), {0X45,0x1B}},                 
	{LCM_SEND(2), {0X46,0x44}},                 
	{LCM_SEND(2), {0X47,0x44}},                 

	{LCM_SEND(2), {0X50,0x68}},                 
	{LCM_SEND(2), {0X51,0x68}},                 
	{LCM_SEND(2), {0X52,0x00}},                 
	{LCM_SEND(2), {0X53,0x64}},                 


	
	{LCM_SEND(2), {0XA0,0x00}},  
	{LCM_SEND(2), {0XA1,0x00}},  
	{LCM_SEND(2), {0XA2,0x03}},  
	{LCM_SEND(2), {0XA3,0x0E}},  
	{LCM_SEND(2), {0XA4,0x08}},  
	{LCM_SEND(2), {0XA5,0x1F}},  
	{LCM_SEND(2), {0XA6,0x0F}},  
	{LCM_SEND(2), {0XA7,0x0B}},  
	{LCM_SEND(2), {0XA8,0x03}},  
	{LCM_SEND(2), {0XA9,0x06}},  
	{LCM_SEND(2), {0XAA,0x05}},  
	{LCM_SEND(2), {0XAB,0x02}},  
	{LCM_SEND(2), {0XAC,0x00}},  
	{LCM_SEND(2), {0XAD,0x20}},  
	{LCM_SEND(2), {0XAE,0x17}},  
	{LCM_SEND(2), {0XAF,0x00}},  

	
	{LCM_SEND(2), {0XC0,0x00}},  
	{LCM_SEND(2), {0XC1,0x04}},  
	{LCM_SEND(2), {0XC2,0x0F}},  
	{LCM_SEND(2), {0XC3,0x10}},  
	{LCM_SEND(2), {0XC4,0x0B}},  
	{LCM_SEND(2), {0XC5,0x1E}},  
	{LCM_SEND(2), {0XC6,0x09}},  
	{LCM_SEND(2), {0XC7,0x0A}},  
	{LCM_SEND(2), {0XC8,0x00}},  
	{LCM_SEND(2), {0XC9,0x0A}},  
	{LCM_SEND(2), {0XCA,0x01}},  
	{LCM_SEND(2), {0XCB,0x06}},  
	{LCM_SEND(2), {0XCC,0x09}},  
	{LCM_SEND(2), {0XCD,0x1A}},  
	{LCM_SEND(2), {0XCE,0x1A}},  
	{LCM_SEND(2), {0XCF,0x00}},  


	
	
	
	{LCM_SEND(8), {6, 0,0xFF,0xFF,0x98,0x06,0x04,0x06}},     
	{LCM_SEND(2), {0X00,0xA0}},
	{LCM_SEND(2), {0X01,0x05}},
	{LCM_SEND(2), {0X02,0x00}},    
	{LCM_SEND(2), {0X03,0x00}},
	{LCM_SEND(2), {0X04,0x01}},
	{LCM_SEND(2), {0X05,0x01}},
	{LCM_SEND(2), {0X06,0x88}},    
	{LCM_SEND(2), {0X07,0x04}},
	{LCM_SEND(2), {0X08,0x01}},
	{LCM_SEND(2), {0X09,0x90}},    
	{LCM_SEND(2), {0X0A,0x04}},    
	{LCM_SEND(2), {0X0B,0x01}},    
	{LCM_SEND(2), {0X0C,0x01}},
	{LCM_SEND(2), {0X0D,0x01}},
	{LCM_SEND(2), {0X0E,0x00}},
	{LCM_SEND(2), {0X0F,0x00}},
	{LCM_SEND(2), {0X10,0x55}},
	{LCM_SEND(2), {0X11,0x50}},
	{LCM_SEND(2), {0X12,0x01}},
	{LCM_SEND(2), {0X13,0x85}},
	{LCM_SEND(2), {0X14,0x85}},
	{LCM_SEND(2), {0X15,0xC0}},
	{LCM_SEND(2), {0X16,0x0B}},
	{LCM_SEND(2), {0X17,0x00}},
	{LCM_SEND(2), {0X18,0x00}},
	{LCM_SEND(2), {0X19,0x00}},
	{LCM_SEND(2), {0X1A,0x00}},
	{LCM_SEND(2), {0X1B,0x00}},
	{LCM_SEND(2), {0X1C,0x00}},
	{LCM_SEND(2), {0X1D,0x00}},


	{LCM_SEND(2), {0X20,0x01}},
	{LCM_SEND(2), {0X21,0x23}},
	{LCM_SEND(2), {0X22,0x45}},
	{LCM_SEND(2), {0X23,0x67}},
	{LCM_SEND(2), {0X24,0x01}},
	{LCM_SEND(2), {0X25,0x23}},
	{LCM_SEND(2), {0X26,0x45}},
	{LCM_SEND(2), {0X27,0x67}},


	{LCM_SEND(2), {0X30,0x02}},
	{LCM_SEND(2), {0X31,0x22}},
	{LCM_SEND(2), {0X32,0x11}},
	{LCM_SEND(2), {0X33,0xAA}},
	{LCM_SEND(2), {0X34,0xBB}},
	{LCM_SEND(2), {0X35,0x66}},
	{LCM_SEND(2), {0X36,0x00}},
	{LCM_SEND(2), {0X37,0x22}},
	{LCM_SEND(2), {0X38,0x22}},
	{LCM_SEND(2), {0X39,0x22}},
	{LCM_SEND(2), {0X3A,0x22}},
	{LCM_SEND(2), {0X3B,0x22}},
	{LCM_SEND(2), {0X3C,0x22}},
	{LCM_SEND(2), {0X3D,0x22}},
	{LCM_SEND(2), {0X3E,0x22}},
	{LCM_SEND(2), {0X3F,0x22}},
	{LCM_SEND(2), {0X40,0x22}},
	{LCM_SEND(2), {0X52,0x10}},  
	{LCM_SEND(2), {0X53,0x10}},  


	
	
	
	{LCM_SEND(8), {6, 0,0xFF,0xFF,0x98,0x06,0x04,0x07}},     

	{LCM_SEND(2), {0X18,0x1D}},
	{LCM_SEND(2), {0X17,0x12}},  
	{LCM_SEND(2), {0X02,0x77}},
	{LCM_SEND(2), {0XE1,0x79}},
	{LCM_SEND(2), {0X06,0x13}},    
	
	
	
	{LCM_SEND(8), {6, 0,0xFF,0xFF,0x98,0x06,0x04,0x00}},      
	{LCM_SEND(2), {0X3A,0x77}},

	{LCM_SEND(1), {0x11}},
	{LCM_SLEEP(120)},     
	        
	{LCM_SEND(1), {0x29}},
	{LCM_SLEEP(1)},       
};

static LCM_Force_Cmd_Code rd_prep_code[]={
	{0x39, {LCM_SEND(8), {0x6, 0, 0xFF, 0xFF, 0x98, 0x06,0x04,0x01}}},
	{0x37, {LCM_SEND(2), {0x3, 0}}},
};

static LCM_Init_Code disp_on =  {LCM_SEND(1), {0x29}};

static LCM_Init_Code sleep_in[] =  {LCM_SEND(1), {0x10}};

static LCM_Init_Code sleep_out[] =  {LCM_SEND(1), {0x11}};

static int32_t ili9806e_boe_mipi_init(struct panel_spec *self)
{
	int32_t i;
	LCM_Init_Code *init = init_data;
	unsigned int tag;

	mipi_set_cmd_mode_t mipi_set_cmd_mode = self->info.mipi->ops->mipi_set_cmd_mode;
	mipi_gen_write_t mipi_gen_write = self->info.mipi->ops->mipi_gen_write;

	LCD_PRINT("lcd_ili9806e_boe_init\n");

	mipi_set_cmd_mode();

	for(i = 0; i < ARRAY_SIZE(init_data); i++){
		tag = (init->tag >>24);
		if(tag & LCM_TAG_SEND){
			mipi_gen_write(init->data, (init->tag & LCM_TAG_MASK));
			udelay(20);
		}else if(tag & LCM_TAG_SLEEP){
			
				msleep(init->tag & LCM_TAG_MASK);
		}
		init++;
	}

	return 0;
}

static uint32_t ili9806e_boe_readid(struct panel_spec *self)
{
	
	int32_t i = 0;
	uint32_t j =0;
	LCM_Force_Cmd_Code * rd_prepare = rd_prep_code;
	uint8_t read_data[3] = {0};
	int32_t read_rtn = 0;
	unsigned int tag = 0;
	mipi_set_cmd_mode_t mipi_set_cmd_mode = self->info.mipi->ops->mipi_set_cmd_mode;
	mipi_force_write_t mipi_force_write = self->info.mipi->ops->mipi_force_write;
	mipi_force_read_t mipi_force_read = self->info.mipi->ops->mipi_force_read;
        mipi_set_lp_mode_t mipi_set_lp_mode = self->info.mipi->ops->mipi_set_lp_mode;
        mipi_set_hs_mode_t mipi_set_hs_mode = self->info.mipi->ops->mipi_set_hs_mode;
	mipi_eotp_set_t mipi_eotp_set = self->info.mipi->ops->mipi_eotp_set;

	LCD_PRINT("lcd_ili9806e_boe_mipi read id!\n");
	mipi_set_lp_mode();

	
	for(j = 0; j < 4; j++){
		rd_prepare = rd_prep_code;
		for(i = 0; i < ARRAY_SIZE(rd_prep_code); i++){
			tag = (rd_prepare->real_cmd_code.tag >> 24);
			if(tag & LCM_TAG_SEND){
				mipi_force_write(rd_prepare->datatype, rd_prepare->real_cmd_code.data, (rd_prepare->real_cmd_code.tag & LCM_TAG_MASK));
			}else if(tag & LCM_TAG_SLEEP){
				msleep((rd_prepare->real_cmd_code.tag & LCM_TAG_MASK));
			}
			rd_prepare++;
		}
		mdelay(50);
		read_rtn = mipi_force_read(0x02, 1,(uint8_t *)read_data);
		LCD_PRINT("lcd_ili9806e_boe_mipi read id 0x02 value is 0x%x!\n", read_data[0]);

		if((0x04 == read_data[0])){
			LCD_PRINT("lcd_ili9806e_boe_mipi read id success!\n");
			return 0x04;
		}
	}
	mdelay(5);
	mipi_set_hs_mode();
	return 0;
}

static int32_t ili9806e_boe_enter_sleep(struct panel_spec *self, uint8_t is_sleep)
{
	int32_t i;
	LCM_Init_Code *sleep_in_out = NULL;
	unsigned int tag;
	int32_t size = 0;

	mipi_gen_write_t mipi_gen_write = self->info.mipi->ops->mipi_gen_write;
	mipi_eotp_set_t mipi_eotp_set = self->info.mipi->ops->mipi_eotp_set;

	LCD_PRINT("ssd2075_enter_sleep, is_sleep = %d\n", is_sleep);

	if(is_sleep){
		sleep_in_out = sleep_in;
		size = ARRAY_SIZE(sleep_in);
	}else{
		sleep_in_out = sleep_out;
		size = ARRAY_SIZE(sleep_out);
	}
	mipi_eotp_set(1,0);

	for(i = 0; i <size ; i++){
		tag = (sleep_in_out->tag >>24);
		if(tag & LCM_TAG_SEND){
			mipi_gen_write(sleep_in_out->data, (sleep_in_out->tag & LCM_TAG_MASK));
		}else if(tag & LCM_TAG_SLEEP){
			
			msleep((sleep_in_out->tag & LCM_TAG_MASK));
		}
		sleep_in_out++;
	}
	return 0;
}

static uint32_t ili9806e_boe_readpowermode(struct panel_spec *self)
{
	int32_t i = 0;
	uint32_t j =0;
	LCM_Force_Cmd_Code * rd_prepare = rd_prep_code;
	uint8_t read_data[1] = {0};
	int32_t read_rtn = 0;
	unsigned int tag = 0;
	uint32_t reg_val_1 = 0;
	uint32_t reg_val_2 = 0;

	mipi_force_write_t mipi_force_write = self->info.mipi->ops->mipi_force_write;
	mipi_force_read_t mipi_force_read = self->info.mipi->ops->mipi_force_read;
	mipi_eotp_set_t mipi_eotp_set = self->info.mipi->ops->mipi_eotp_set;

	pr_debug("lcd_ili9806e_boe_mipi read power mode!\n");
	mipi_eotp_set(0,1);

	for(j = 0; j < 4; j++){
		rd_prepare = rd_prep_code;
		for(i = 0; i < ARRAY_SIZE(rd_prep_code); i++){
			tag = (rd_prepare->real_cmd_code.tag >> 24);
			if(tag & LCM_TAG_SEND){
				mipi_force_write(rd_prepare->datatype, rd_prepare->real_cmd_code.data, (rd_prepare->real_cmd_code.tag & LCM_TAG_MASK));
			}else if(tag & LCM_TAG_SLEEP){
				msleep((rd_prepare->real_cmd_code.tag & LCM_TAG_MASK));
			}
			rd_prepare++;
		}

		read_rtn = mipi_force_read(0x0A, 1,(uint8_t *)read_data);
		

		if((0x9c == read_data[0])  && (0 == read_rtn)){
			LCD_PRINT("lcd_ili9806e_boe_mipi read power mode success!\n");
			mipi_eotp_set(1,1);
			return 0x9c;
		}
	}

	mipi_eotp_set(1,1);
	return 0x0;
}


static uint32_t ili9806e_boe_check_esd(struct panel_spec *self)
{
	uint32_t power_mode;

	LCD_PRINT("ili9806e_boe_check_esd!\n");
	mipi_set_lp_mode_t mipi_set_data_lp_mode = self->info.mipi->ops->mipi_set_data_lp_mode;
	mipi_set_hs_mode_t mipi_set_data_hs_mode = self->info.mipi->ops->mipi_set_data_hs_mode;

	mipi_set_lp_mode_t mipi_set_lp_mode = self->info.mipi->ops->mipi_set_lp_mode;
	mipi_set_hs_mode_t mipi_set_hs_mode = self->info.mipi->ops->mipi_set_hs_mode;
	uint16_t work_mode = self->info.mipi->work_mode;

	if(SPRDFB_MIPI_MODE_CMD==work_mode){
		mipi_set_lp_mode();
	}else{
		mipi_set_data_lp_mode();
	}
	power_mode = ili9806e_boe_readpowermode(self);
	
	if(SPRDFB_MIPI_MODE_CMD==work_mode){
		mipi_set_hs_mode();
	}else{
		mipi_set_data_hs_mode();
	}
	if(power_mode == 0x9c){
		LCD_PRINT("ili9806e_boe_check_esd OK!\n");
		return 1;
	}else{
		LCD_PRINT("ili9806e_boe_check_esd fail!(0x%x)\n", power_mode);
		return 0;
	}
}


static struct panel_operations lcd_ili9806e_boe_mipi_operations = {
	.panel_init = ili9806e_boe_mipi_init,
	.panel_readid = ili9806e_boe_readid,
	.panel_enter_sleep = ili9806e_boe_enter_sleep,
};

static struct timing_rgb lcd_ili9806e_boe_mipi_timing = {
	.hfp = 80,  
	.hbp = 60,
	.hsync = 10,
	.vfp = 20, 
	.vbp = 18,
	.vsync =2, 
};

static struct info_mipi lcd_ili9806e_boe_mipi_info = {
	.work_mode  = SPRDFB_MIPI_MODE_VIDEO,
	.video_bus_width = 24, 
	.lan_number = 2,
	.phy_feq = 500*1000,
	.h_sync_pol = SPRDFB_POLARITY_POS,
	.v_sync_pol = SPRDFB_POLARITY_POS,
	.de_pol = SPRDFB_POLARITY_POS,
	.te_pol = SPRDFB_POLARITY_POS,
	.color_mode_pol = SPRDFB_POLARITY_NEG,
	.shut_down_pol = SPRDFB_POLARITY_NEG,
	.timing = &lcd_ili9806e_boe_mipi_timing,
	.ops = NULL,
};

struct panel_spec lcd_ili9806e_boe_mipi_spec = {
	
	.width = 480,
	.height = 800,
	.fps = 60,
	.type = LCD_MODE_DSI,
	.direction = LCD_DIRECT_NORMAL,
	.is_clean_lcd = true,
	.info = {
		.mipi = &lcd_ili9806e_boe_mipi_info
	},
	.ops = &lcd_ili9806e_boe_mipi_operations,
};

struct panel_cfg lcd_ili9806e_boe_mipi = {
	
	.dev_id = SPRDFB_MAINLCD_ID,
	.lcd_id = 0x04,
	.lcd_name = "lcd_ili9806e_boe_mipi",
	.panel = &lcd_ili9806e_boe_mipi_spec,
};

static int __init lcd_ili9806e_boe_mipi_init(void)
{
	return sprdfb_panel_register(&lcd_ili9806e_boe_mipi);
}

subsys_initcall(lcd_ili9806e_boe_mipi_init);
