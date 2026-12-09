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
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <mach/hardware.h>
#include <mach/board.h>
#include <mach/adi.h>
#include <linux/platform_device.h>

#include <asm/gpio.h>
#include <linux/delay.h>
#include <linux/pwm.h>
#include <linux/clk.h>
#include <linux/err.h>
#include <linux/of.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/fb.h>
#include <linux/io.h>
#if 0
int sprd_flash_on(void)
{
	printk("sprd_flash_on \n");
	gpio_request(GPIO_CAM_FLASH_EN,"cam_flash_en");
	gpio_request(GPIO_CAM_FLASH_TORCH_MODE,"cam_flash_mode");
	gpio_direction_output(GPIO_CAM_FLASH_EN, 0);
	gpio_set_value(GPIO_CAM_FLASH_EN, 1);
	gpio_direction_output(GPIO_CAM_FLASH_TORCH_MODE, 0);
	gpio_set_value(GPIO_CAM_FLASH_TORCH_MODE, 0);
	msleep(2);
	gpio_set_value(GPIO_CAM_FLASH_TORCH_MODE,1);
	msleep(5);
	return 0;
}

int sprd_flash_high_light(void)
{
	printk("sprd_flash_high_light \n");
	gpio_request(GPIO_CAM_FLASH_EN,"cam_flash_en");
	gpio_request(GPIO_CAM_FLASH_TORCH_MODE,"cam_flash_mode");
        gpio_direction_output(GPIO_CAM_FLASH_TORCH_MODE, 1);        
 	gpio_direction_output(GPIO_CAM_FLASH_EN, 0); 
        msleep(2);
        gpio_set_value(GPIO_CAM_FLASH_EN, 1);
        return 0;
}

int sprd_flash_close(void)
{
	printk("sprd_flash_close \n");
        gpio_set_value(GPIO_CAM_FLASH_EN, 0);
	gpio_set_value(GPIO_CAM_FLASH_TORCH_MODE, 0);
	msleep(6);
        gpio_free(GPIO_CAM_FLASH_EN);
	gpio_free(GPIO_CAM_FLASH_TORCH_MODE);
	return 0;
}
#endif
#if 0
int sprd_flash_on(void)
{
	printk("sprd_flash_on \n");
	sci_adi_clr(SPRD_ADISLAVE_BASE + SPRD_FLASH_OFST, SPRD_FLASH_HIGH_VAL);
	sci_adi_set(SPRD_ADISLAVE_BASE + SPRD_FLASH_OFST, SPRD_FLASH_CTRL_BIT | SPRD_FLASH_LOW_VAL); 
	return 0;
}

int sprd_flash_high_light(void)
{
	printk("sprd_flash_high_light \n");
	sci_adi_set(SPRD_ADISLAVE_BASE + SPRD_FLASH_OFST, SPRD_FLASH_CTRL_BIT | SPRD_FLASH_HIGH_VAL); 
	return 0;
}

int sprd_flash_close(void)
{
	printk("sprd_flash_close \n");
	sci_adi_clr(SPRD_ADISLAVE_BASE + SPRD_FLASH_OFST, SPRD_FLASH_CTRL_BIT | SPRD_FLASH_HIGH_VAL);
	return 0;
}
#endif


#define        FLASH_PRESCALE    (0x0000)
#define        FLASH_CNT         (0x0004)
#define        FLASH_TONE_DIV    (0x0008)
#define        FLASH_PAT_LOW     (0x000C)
#define        FLASH_PAT_HIG     (0x0010)

#define        FLASH_ENABLE      (1 << 8)
#define        FLASH_DUTY            (1 << 8)
#define        FLASH_MOD             0
#define        FLASH_DIV             0x190
#define        FLASH_LOW             0xffff
#define        FLASH_HIG             0xffff
#define        FLASH_SCALE        1
#define        FLASH_REG_MSK     0xffff
#define        FLASH_MOD_MAX     0xff
#define        FLASH_DUTY_MAX     0x7f

static int pwm_index = 1;
#if 1
struct sprd_pwm_flashlight_device {     
        int brightness_max;
        int brightness_min;
        int pwm_index;   
        struct clk *clk;
};
struct pwm_device * pwn_d;
struct clk* flash_clk =NULL;

int sprd_flash_clk_init(struct platform_device *pdev)
{
	struct clk* ext_26m = NULL;
	
        char pwm_clk_name[32];

	sprintf(pwm_clk_name, "%s%d", "clk_pwm", pwm_index);
        flash_clk = clk_get(&pdev->dev, pwm_clk_name);
        if (IS_ERR(flash_clk)) {
                printk("get pwm's clk failed!\n");
                return -ENODEV;
        }

        ext_26m = clk_get(NULL, "ext_26m");
        if (IS_ERR(ext_26m)) {
                printk("get pwm's ext_26m failed!\n");
                return -ENODEV;
        }

        clk_set_parent(flash_clk,ext_26m);
	gpio_request(GPIO_CAM_FLASH_EN,"cam_flash_en");	
	printk("%s: init ok !\n",__FUNCTION__);
	return 0;
}

static void pwm_clk_en(int enable)
{
        unsigned long spin_lock_flags;
        static int current_state = 0;

        if (1 == enable) {
                if (0 == current_state) {
                        clk_prepare_enable(flash_clk);
                        current_state = 1;
                }
        } else {
                if (1 == current_state) {
                        clk_disable_unprepare(flash_clk);
                        current_state = 0;
                }
        }

        return;
}
static void pwm_write(int index, uint32_t value, uint32_t reg)
{
        
        __raw_writel(value, SPRD_PWM_BASE + index * 0x20 + reg);
}

int sprd_flash_on(void)
{
	printk("sprd_flash_on E:\n");
	
	gpio_direction_output(GPIO_CAM_FLASH_EN, 0);
	gpio_set_value(GPIO_CAM_FLASH_EN,0);
	
	


             
                pwm_clk_en(1);
		
		
		pwm_write(pwm_index, FLASH_SCALE , FLASH_PRESCALE);
                pwm_write(pwm_index, (255<<8)|FLASH_MOD_MAX, FLASH_CNT);
                pwm_write(pwm_index, FLASH_REG_MSK, FLASH_PAT_LOW);
                pwm_write(pwm_index, FLASH_REG_MSK, FLASH_PAT_HIG);
                pwm_write(pwm_index, FLASH_ENABLE, FLASH_PRESCALE);
                usleep_range(5*1000,6*1000);
	
               
                pwm_write(pwm_index, (227<<8)|FLASH_MOD_MAX, FLASH_CNT);
                
                
                
	
        
	
	
	
	
	printk("sprd_flash_on X:\n");
	return 0;	
}

int sprd_flash_high_light(void)
{
	printk("sprd_flash_high_light E:\n");
	pwm_clk_en(1);
	pwm_write(pwm_index, FLASH_SCALE , FLASH_PRESCALE);
        pwm_write(pwm_index, (237<<8)|FLASH_MOD_MAX, FLASH_CNT);
        pwm_write(pwm_index, FLASH_REG_MSK, FLASH_PAT_LOW);
        pwm_write(pwm_index, FLASH_REG_MSK, FLASH_PAT_HIG);
        pwm_write(pwm_index, FLASH_ENABLE, FLASH_PRESCALE);
        usleep_range(2*1000,3*1000);
	gpio_set_value(GPIO_CAM_FLASH_EN,1);
	printk("sprd_flash_high_light X:\n");
	return 0;
}

int sprd_flash_close(void)
{
	printk("sprd_flash_close \n");
	gpio_direction_output(GPIO_CAM_FLASH_EN, 0);
	gpio_set_value(GPIO_CAM_FLASH_EN,0);

	pwm_write(pwm_index, 0 , FLASH_PRESCALE);
	
	
        usleep_range(7*1000,8*1000);

	
	
	
	pwm_clk_en(0);

	return 0;
}
#endif
