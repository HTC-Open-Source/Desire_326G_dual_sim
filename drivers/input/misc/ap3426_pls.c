/*
 * File:         ap3426_pls.c
 * Based on:
 * Author:       Kaku Kuo <kaku.kuo@dyna-image.com>
 *
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
    *
 */
#define pr_fmt(fmt)	"%s: " fmt, __func__

#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/module.h>
#include <linux/jiffies.h>
#include <linux/i2c.h>
#include <linux/i2c-dev.h>
#include <linux/miscdevice.h>
#include <linux/mutex.h>
#include <linux/mm.h>
#include <linux/device.h>
#include <linux/interrupt.h>
#include <linux/delay.h>
#include <linux/sysctl.h>
#include <linux/input.h>
#include <linux/gpio.h>
#include <linux/irq.h>
#include <linux/earlysuspend.h>
#include <linux/platform_device.h>
#include <asm/uaccess.h>
#include <linux/slab.h>
#include <linux/wakelock.h>
#include <linux/of.h>
#include <linux/of_fdt.h>
#include <linux/of_platform.h>
#include <linux/i2c/ap3426_pls.h>

#ifdef DEBUG
#define pr_log(fmt, arg...)	printk("%s: " fmt, __func__, ##arg)
#else
#define pr_log(fmt, arg...)
#endif


#define PLS_DEBUG 0
#define DEBUG_I2C_DATA 0


#if PLS_DEBUG
#define PLS_DBG(format, ...)	\
		printk(KERN_INFO "AP3426 " format "\n", ## __VA_ARGS__)
#else
#define PLS_DBG(format, ...)
#endif

static atomic_t p_flag;
static atomic_t l_flag;

static struct i2c_client *this_client;
static int ap3426_pls_opened = 0;

static u8 ap3426_pls_state = 0; 


typedef  struct _ap3426_pls_t{
	int gpio; 
	bool irq_disabled; 
	spinlock_t irq_lock; 
	struct input_dev *input;
	struct i2c_client *client;
	struct work_struct	work;
	struct workqueue_struct *ltr_work_queue;
#ifdef CONFIG_HAS_EARLYSUSPEND	
	struct early_suspend ltr_early_suspend;
#endif
}ap3426_pls_t;


static ssize_t ap3426_pls_show_state(struct device* cd,struct device_attribute *attr, char* buf);
static ssize_t ap3426_pls_store_state(struct device* cd, struct device_attribute *attr,const char* buf, size_t len);
static ssize_t ap3426_pls_show_version(struct device* cd,struct device_attribute *attr, char* buf);
static void ap3426_pls_early_suspend(struct early_suspend *handler);
static void ap3426_pls_early_resume(struct early_suspend *handler);
static int ap3426_pls_write_data(unsigned char addr, unsigned char data);
static int ap3426_pls_read_data(unsigned char addr, unsigned char *data);
static int ap3426_pls_enable(SENSOR_TYPE type);
static int ap3426_pls_disable(SENSOR_TYPE type);
static void ap3426_pls_report_init(void);


static int ap3426_range[4] = {32768,8912,2048,512};

#if 0
static u8 ap3426_reg[AP3426_NUM_CACHABLE_REGS] = 
	{0x00,0x01,0x02,0x06,0x0a,0x0b,0x0c,0x0d,0x0e,0x0f,
	 0x10,0x14,0x1a,0x1b,0x1c,0x1d,
	 0x20,0x21,0x22,0x23,0x24,0x25,0x26,0x28,0x29,0x2a,0x2b,0x2c,0x2d};
#endif

int reg_num = 0;

int cali = 100;

static struct wake_lock pls_dwork_wakelock;

static DEVICE_ATTR(state, S_IRUGO | S_IWUSR, ap3426_pls_show_state, ap3426_pls_store_state);
static DEVICE_ATTR(version, S_IRUGO | S_IWUSR, ap3426_pls_show_version, NULL);

static int ap3426_read_reg(u32 reg, uint8_t mask, uint8_t shift)
{
	unsigned char regvalue;
	
	ap3426_pls_read_data(reg,&regvalue);
	

	
	
	return (regvalue & mask) >> shift;
}

static int ap3426_write_reg(u32 reg, uint8_t mask, uint8_t shift, uint8_t val)
{
	
	int ret = 0;
	u8 tmp;
	

	
	
	

	
	ap3426_pls_read_data(reg,&tmp);
	
	tmp &= ~mask;
	tmp |= val << shift;
	
	
	ret = ap3426_pls_write_data(reg, tmp);

	
	

	
	return ret;
}

#if 0
static int ap3426_get_mode(void)
{
	int ret;
	ret = ap3426_read_reg(AP3426_MODE_COMMAND,
			AP3426_MODE_MASK, AP3426_MODE_SHIFT);
	return ret;
}
#endif
static int ap3426_set_mode(int mode)
{
	int ret;
	ret = ap3426_write_reg(AP3426_MODE_COMMAND,
				AP3426_MODE_MASK, AP3426_MODE_SHIFT, mode);
	return ret;
}
#if 0
static int ap3426_get_aif(void)
{
	int ret;
	ret = ap3426_read_reg(AP3426_AIF_COMMAND,
			AP3426_AIF_MASK, AP3426_AIF_SHIFT);
	return ret;
}
#endif
static int ap3426_set_aif(int mode)
{
	int ret;
	ret = ap3426_write_reg(AP3426_AIF_COMMAND,
			AP3426_AIF_MASK, AP3426_AIF_SHIFT, mode);
	return ret;
}
#if 0
static int ap3426_get_pif(void)
{
	int ret;
	ret = ap3426_read_reg(AP3426_PIF_COMMAND,
			AP3426_PIF_MASK, AP3426_PIF_SHIFT);
	return ret;
}
#endif
static int ap3426_set_pif(int mode)
{
	int ret;
	ret = ap3426_write_reg(AP3426_PIF_COMMAND,
			AP3426_PIF_MASK, AP3426_PIF_SHIFT, mode);
	return ret;
}

static int ap3426_get_range(void)
{
	u8 idx = ap3426_read_reg(AP3426_RAN_COMMAND,
		AP3426_RAN_MASK, AP3426_RAN_SHIFT); 
	PLS_DBG("%s result=%d", __func__,ap3426_range[idx]);
	return ap3426_range[idx];
}
#if 0
static int ap3426_set_range(int range)
{
	return ap3426_write_reg(AP3426_RAN_COMMAND,
		AP3426_RAN_MASK, AP3426_RAN_SHIFT, range);;
}
#endif
#if 0
static int ap3426_get_adc_value()
{
	
	unsigned int lsb, msb, range;
	unsigned long tmp;

	
	lsb = ap3426_read_reg(AP3426_ADC_LSB,0xFF,0);
	

	if (lsb < 0) {
		
		return lsb;
	}

	msb = ap3426_read_reg(AP3426_ADC_MSB,0xFF,0);
	

	if (msb < 0)
		return msb;

	range = ap3426_get_range();

	tmp = (((msb << 8) | lsb) * range) >> 16;
	tmp *= cali;

	return (tmp / 100);
}
#endif
#if 0
static int ap3426_get_object()
{
	
	int val;

	
	val = ap3426_read_reg(AP3426_OBJ_COMMAND,AP3426_OBJ_MASK,AP3426_OBJ_SHIFT);
	

	

	return val ;
}
#endif
#if 0
static int ap3426_get_intstat()
{
	int val;
	
	val = ap3426_read_reg(AP3426_INT_COMMAND,AP3426_INT_MASK,AP3426_INT_SHIFT);
	

	return val ;
}
#endif
#if 0
static int ap3426_get_px_value()
{
	
	int lsb, msb;

	
	lsb = ap3426_read_reg( AP3426_PX_LSB, 0xFF,0);

	if (lsb < 0) {
		
		return lsb;
	}

	msb = ap3426_read_reg( AP3426_PX_MSB, 0xFF,0);
	

	if (msb < 0)
		return msb;

	return (u32)(((msb & AP3426_PX_MSB_MASK) << 4) | (lsb & AP3426_PX_LSB_MASK));
}
#endif
static ssize_t ap3426_pls_show_state(struct device* cd,
				     struct device_attribute *attr, char* buf)
{
#if 0
	ssize_t ret = 0;
	if(ap3426_pls_state == 1)
		sprintf(buf, "enabled\n");
	else
		sprintf(buf, "disabled\n");
	ret = strlen(buf) + 1;
	return ret;
#endif
	return sprintf(buf, "ap3426_pls_state = %u\n"
					"ap3426_pls_opened = %d\n", 
					ap3426_pls_state, 
					ap3426_pls_opened);
}

static ssize_t ap3426_pls_store_state(struct device* cd, struct device_attribute *attr,
		       const char* buf, size_t len)
{
	unsigned long on_off = simple_strtoul(buf, NULL, 10);
	if (on_off == 0) {
		pr_log("disable ap3426 L/R both\n");
		ap3426_pls_disable(AP3426_PLS_BOTH);
		ap3426_pls_state = AP3426_PLS_BOTH_DEACTIVE;
	} else if (on_off == 1) {
		pr_log("enable ap3426 L\n");
		ap3426_pls_disable(AP3426_PLS_PXY);
		ap3426_pls_enable(AP3426_PLS_ALPS);
		ap3426_pls_state = AP3426_PLS_ALPS_ACTIVE;
	} else if (on_off == 2) {
		pr_log("enable ap3426 P\n");
		ap3426_pls_disable(AP3426_PLS_ALPS);
		ap3426_pls_enable(AP3426_PLS_PXY);
		ap3426_pls_state = AP3426_PLS_PXY_ACTIVE;
	} else if (on_off == 3) {
		pr_log("enable ap3426 L/R both\n");
		ap3426_pls_enable(AP3426_PLS_BOTH);
		ap3426_pls_state = AP3426_PLS_BOTH_ACTIVE;
	} else {
		pr_log("invalid state !\n");
		return -1;
	}
	return len;
}

static ssize_t ap3426_pls_show_version(struct device* cd,
				     struct device_attribute *attr, char* buf)
{
	ssize_t ret = 0;
	sprintf(buf, "AP3426");	
	ret = strlen(buf) + 1;
	return ret;
}

static int ap3426_pls_create_sysfs(struct i2c_client *client)
{
	int err;
	struct device *dev = &(client->dev);
	err = device_create_file(dev, &dev_attr_state);
	err = device_create_file(dev, &dev_attr_version);
	return err;
}

#if 0
static void ap3426_pls_irq_enable(ap3426_pls_t *pls)
{
    unsigned long flags;
	
    spin_lock_irqsave(&pls->irq_lock, flags);
    if (pls->irq_disabled) {
        enable_irq(pls->client->irq);
        pls->irq_disabled = false; 
    }
    spin_unlock_irqrestore(&pls->irq_lock, flags);
}

static void ap3426_pls_irq_disable(ap3426_pls_t *pls)
{
    unsigned long flags;

    spin_lock_irqsave(&pls->irq_lock, flags);
    if (!pls->irq_disabled) { 
        disable_irq_nosync(pls->client->irq);
		pls->irq_disabled = true;
    }
    spin_unlock_irqrestore(&pls->irq_lock, flags); 
}
#endif

static int ap3426_pls_enable(SENSOR_TYPE type)
{
	int ret;
    int pxy_flag, apls_flag;
	
	pr_log("type = %d, called by %pS\n", 
		   type, __builtin_return_address(0));
	
	wake_lock(&pls_dwork_wakelock);
	switch (type) {
		case AP3426_PLS_ALPS:
            pxy_flag = atomic_read(&p_flag);
            if( pxy_flag == 1)
                ret = AP3426_PLS_BOTH_ACTIVE;
            else
                ret = AP3426_PLS_ALPS_ACTIVE;
			ap3426_set_mode(ret);
			break;
		case AP3426_PLS_PXY:
            apls_flag = atomic_read(&l_flag);
            if(apls_flag == 1)
                ret = AP3426_PLS_BOTH_ACTIVE;
            else
                ret = AP3426_PLS_PXY_ACTIVE;
			ap3426_set_mode(ret);
			break;
		case AP3426_PLS_BOTH:
			ret = AP3426_PLS_BOTH_ACTIVE;
			ap3426_set_mode(ret);
			break;
		default:
			ret = -1;
			break;
	}	

	if (ret != -1)
		ap3426_pls_state = ret;
		
	pr_log("mode %d has been setted\n", ret);
	return ret;
}

static int ap3426_pls_disable(SENSOR_TYPE type)
{
	int ret;
	int pxy_flag, apls_flag;

	pr_log("type = %d, called by %pS\n", 
		   type, __builtin_return_address(0));
	
	switch (type) {
		case AP3426_PLS_ALPS:
			pxy_flag = atomic_read(&p_flag);
			if( pxy_flag == 0){
				ret = AP3426_PLS_BOTH_DEACTIVE;
				ap3426_set_mode(ret);
				wake_unlock(&pls_dwork_wakelock);
			}else{
				ret = AP3426_PLS_PXY_ACTIVE;
				ap3426_set_mode(ret);
			}
			break;
		case AP3426_PLS_PXY:
			apls_flag = atomic_read(&l_flag);
			if(apls_flag == 0){
				ret = AP3426_PLS_BOTH_DEACTIVE;
				ap3426_set_mode(ret);
				wake_unlock(&pls_dwork_wakelock);
			}else{
				ret = AP3426_PLS_ALPS_ACTIVE;
				ap3426_set_mode(ret);
			}
			break;
		case AP3426_PLS_BOTH:
			ret = AP3426_PLS_BOTH_DEACTIVE;
			ap3426_set_mode(ret);
			wake_unlock(&pls_dwork_wakelock);
			break;
		default:
			ret = -1;
			break;

	}		

	if (ret != -1)
		ap3426_pls_state = (u8)ret;
	
	pr_log("mode %d has been setted\n", ret);
	return ret;

}

static int ap3426_pls_open(struct inode *inode, struct file *file)
{
	if (ap3426_pls_opened)
		return -EBUSY;
	pr_log("open ap3426\n");
	ap3426_pls_opened = 1;
	return 0;
}

static int ap3426_pls_release(struct inode *inode, struct file *file)
{
	ap3426_pls_opened = 0;
	pr_log("close ap3426\n");
	return ap3426_pls_disable(AP3426_PLS_BOTH);
}

static long ap3426_pls_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
	void __user *argp = (void __user *)arg;
	int flag=-1;
	unsigned char data;

	pr_log("cmd = %d\n", _IOC_NR(cmd));

	
	switch (cmd) {
		case LTR_IOCTL_SET_PFLAG:
		case LTR_IOCTL_SET_LFLAG:
			if (copy_from_user(&flag, argp, sizeof(flag)))
				return -EFAULT;

			if (flag < 0 || flag > 1)
				return -EINVAL;

			pr_log("flag from user: %d\n", flag);
			break;
		default:
			break;
	} 

	
	switch (cmd) {
		case LTR_IOCTL_GET_PFLAG:
			flag = atomic_read(&p_flag);
			break;
		
		case LTR_IOCTL_GET_LFLAG:
			flag = atomic_read(&l_flag);
			break;

		case LTR_IOCTL_GET_DATA:
			break;
		
		case LTR_IOCTL_SET_PFLAG:
			atomic_set(&p_flag, flag);	
			if (flag == 1) {
				ap3426_pls_enable(AP3426_PLS_PXY);
			} else if (flag == 0) {
				ap3426_pls_disable(AP3426_PLS_PXY);
			}
			break;
		
		case LTR_IOCTL_SET_LFLAG:
			atomic_set(&l_flag, flag);
			if (flag == 1) {
				ap3426_pls_enable(AP3426_PLS_ALPS);
			} else if(flag == 0) {
				ap3426_pls_disable(AP3426_PLS_ALPS);
			}
			break;
		default:
			pr_err("invalid cmd: %d\n", _IOC_NR(cmd));
		return -EINVAL;
	}

	
	switch (cmd) {
		case LTR_IOCTL_GET_PFLAG:
		case LTR_IOCTL_GET_LFLAG:
			if (copy_to_user(argp, &flag, sizeof(flag)))
				return -EFAULT;

			pr_log("flag to user: %d\n", flag);
			break;
		
		case LTR_IOCTL_GET_DATA:
			
			if (copy_to_user(argp, &data, sizeof(data)))
				return -EFAULT;

			pr_log("data to user: %d\n", flag);
			break;
		
		default:
			break;
	}
	return 0;	
}

static struct file_operations ap3426_pls_fops = {
	.owner				= THIS_MODULE,
	.open				= ap3426_pls_open,
	.release			= ap3426_pls_release,
	.unlocked_ioctl		= ap3426_pls_ioctl,
};

static struct miscdevice ap3426_pls_device = {
	.minor = MISC_DYNAMIC_MINOR,
	.name = AP3426_PLS_DEVICE,
	.fops = &ap3426_pls_fops,
};

static int ap3426_pls_rx_data(char *buf, int len)
{
	uint8_t i;
#if DEBUG_I2C_DATA
	char addr = buf[0];
#endif
	struct i2c_msg msgs[] = {
		{
			.addr	= this_client->addr,
			.flags	= 0,
			.len	= 1,
			.buf	= buf,
		},
		{
			.addr	= this_client->addr,
			.flags	= I2C_M_RD,
			.len	= len,
			.buf	= buf,
		}
	};

	for (i = 0; i < AP3426_PLS_RETRY_COUNT; i++) {
		if (i2c_transfer(this_client->adapter, msgs, 2) >= 0) {
			break;
		}
		mdelay(10);
	}

	if (i >= AP3426_PLS_RETRY_COUNT)
		return -EIO;

#if DEBUG_I2C_DATA
 	printk("ts %s receive to address[0x%x] data_len[%d] retry_times[%d]: \n", __func__, addr, len,i);
	for(i=0; i<len; i++)
		printk("%x, ",buf[i]);
	printk("\n");
#endif	

	return 0;
}

static int ap3426_pls_tx_data(char *buf, int len)
{
	uint8_t i;
#if DEBUG_I2C_DATA
	char addr = buf[0];
#endif
	struct i2c_msg msg[] = {
		{
			.addr	= this_client->addr,
			.flags	= 0,
			.len	= len,
			.buf	= buf,
		}
	};

	for (i = 0; i < AP3426_PLS_RETRY_COUNT; i++) {
		if (i2c_transfer(this_client->adapter, msg, 1) >= 0) {
			break;
		}
		mdelay(10);
	}

	if (i >= AP3426_PLS_RETRY_COUNT)
		return -EIO;

#if DEBUG_I2C_DATA
	printk("ts %s send to address[0x%x] data_len[%d] retry_times[%d]: \n", __func__, addr, len,i);
	for(i=0; i<len-1; i++)
		printk("%x, ",buf[i+1]);
	printk("\n");
#endif
	return 0;
}

static int ap3426_pls_write_data(unsigned char addr, unsigned char data)
{
	unsigned char buf[2];
	buf[0] = addr;
	buf[1] = data;
	return ap3426_pls_tx_data(buf, 2); 
}

static int ap3426_pls_read_data(unsigned char addr, unsigned char *data)
{
	int ret;
	unsigned char buf;
	
	buf = addr;
	ret = ap3426_pls_rx_data(&buf, 1);
	*data = buf;
	return ret;;
}

#if PLS_DEBUG
static void ap3426_pls_reg_dump(void)
{
	unsigned char config,intstatus,alslsb,alsmsb,pslsb,psmsb,alsconfig,psconfig;
	ap3426_pls_read_data(AP3426_MODE_COMMAND,&config);
	ap3426_pls_read_data(AP3426_INT_COMMAND,&intstatus);
	ap3426_pls_read_data(AP3426_ADC_LSB,&alslsb);
	ap3426_pls_read_data(AP3426_ADC_MSB,&alsmsb);
	ap3426_pls_read_data(AP3426_PX_LSB,&pslsb);
	ap3426_pls_read_data(AP3426_PX_MSB,&psmsb);
	ap3426_pls_read_data(AP3426_RAN_COMMAND,&alsconfig);
	ap3426_pls_read_data(AP3426_PIF_COMMAND,&psconfig);

	PLS_DBG("%s: config=0x%x,intstatus=0x%x,alslsb=0x%x,alsmsb=0x%x,pslsb=0x%x,psmsb=0x%x,alsconfig=0x%x, \
		psconfig=0x%x", __func__,  config,intstatus,alslsb,alsmsb,pslsb,psmsb,alsconfig,psconfig);
}
#endif

static int ap3426_pls_reg_init(void)
{
	int ret = 0;

	if (ap3426_pls_write_data(AP3426_ALS_LTHL ,0xf) < 0) {
		pr_err("I2C Write Config Failed\n");
		ret = -1;
	}
	if (ap3426_pls_write_data(AP3426_ALS_LTHH ,0xf) < 0) {
		pr_err("I2C Write Config Failed\n");
		ret = -1;
	}
	if (ap3426_pls_write_data(AP3426_ALS_HTHL ,0x0) < 0) {
		pr_err("I2C Write Config Failed\n");
		ret = -1;
	}
	if (ap3426_pls_write_data(AP3426_ALS_HTHH ,0x0) < 0) {
		pr_err("I2C Write Config Failed\n");
		ret = -1;
	}
	ap3426_set_aif(0x00);
	ap3426_set_pif(0x03);
	if (ap3426_pls_write_data(AP3426_PX_LTHL ,0x1E) < 0) {
		pr_err("I2C Write Config Failed\n");
		ret = -1;
	}
	if (ap3426_pls_write_data(AP3426_PX_LTHH ,0x00) < 0) {
		pr_err("I2C Write Config Failed\n");
		ret = -1;
	}
	if (ap3426_pls_write_data(AP3426_PX_HTHL ,0x3C) < 0) {
		pr_err("I2C Write Config Failed\n");
		ret = -1;
	}
	if (ap3426_pls_write_data(AP3426_PX_HTHH ,0x00) < 0) {
		pr_err("I2C Write Config Failed\n");
		ret = -1;
	}
	
	if (ap3426_pls_write_data(AP3426_PX_LED,0x03) < 0) {
		pr_err("I2C Write Config Failed(LED driver ratio)\n");
		ret = -1;
	}
	if (ap3426_pls_write_data(AP3426_PX_CONFIGURE, 0x08) < 0) {
		pr_err("I2C Write Config Failed\n");
		ret = -1;
	}
	
	if (ap3426_pls_write_data(AP3426_AIF_COMMAND,0x0a) < 0) {
		pr_err("I2C Write Config Failed\n");
		ret = -1;	
	}
#if PLS_DEBUG
	ap3426_pls_reg_dump();
#endif
	return ret;
}

#if 0
static int ap3426_pls_config_pins(struct i2c_client *client)
{
	int ret;
	ap3426_pls_t *pls = i2c_get_clientdata(client);

	ret = gpio_request(pls->gpio, "ALS_PS_INT");
	if (ret < 0)
	   pr_err("failed to request GPIO:%d, ERRNO:%d\n", pls->gpio, ret);
	
	gpio_direction_input(pls->gpio);
	client->irq = gpio_to_irq(pls->gpio);

	msleep(10); 

	return client->irq;
}
#endif

#ifdef CONFIG_HAS_EARLYSUSPEND	
static void ap3426_pls_early_suspend(struct early_suspend *handler)
{
	pr_log("enter\n");
	#if 0
	ap3426_pls_disable(AP3426_PLS_BOTH);
	#endif
}

static void ap3426_pls_early_resume(struct early_suspend *handler)
{	
	pr_log("enter\n");
	#if 0
	ap3426_pls_enable(AP3426_PLS_BOTH);
	#endif
}
#endif

static void ap3426_pls_report_init(void)
{
	ap3426_pls_t *pls = 
		(ap3426_pls_t *)i2c_get_clientdata(this_client);

	input_report_abs(pls->input, ABS_DISTANCE, 1); 
	input_sync(pls->input);
}

static void ap3426_pls_report_dps(unsigned char data, struct input_dev *input)
{
	unsigned char dps_data = (data==1) ? 0: 1;	
	input_report_abs(input, ABS_DISTANCE, dps_data);
	input_sync(input);
}

static void ap3426_pls_report_dls(int data, struct input_dev *input)
{
	int lux; 
	
	
	lux = data * ap3426_get_range() >> 12;
	
	input_report_abs(input, ABS_MISC, lux);
	input_sync(input);
}


static void ap3426_pls_work(struct work_struct *work)
{
	unsigned char int_status,enable;
	unsigned char datal, datah, pobj;
	unsigned char pstatus = 0;
	int adata = 0, pdata = 0;
	ap3426_pls_t *pls = container_of(work, ap3426_pls_t, work);

	
	
	
	ap3426_pls_read_data(AP3426_MODE_COMMAND,&enable);
	ap3426_pls_read_data(AP3426_INT_COMMAND,&int_status);
	ap3426_pls_read_data(AP3426_ADC_LSB,&datal);
	ap3426_pls_read_data(AP3426_ADC_MSB,&datah);		
	adata = datah*256+datal;
	ap3426_pls_read_data(AP3426_PX_LSB,&datal);
	ap3426_pls_read_data(AP3426_PX_MSB,&datah);
	ap3426_pls_read_data(AP3426_OBJ_COMMAND,&pstatus);  
	pdata = ((datah&0x03)<<8) + (datal);       
	

	pobj = (pstatus & 0x10) >> 4;                    

	pr_log("enable = 0x%x, int_status = 0x%x, als data = %d, "
		   "proximity data = %d, %s\n", 
		   enable, int_status, adata, pdata, pobj ? "near" : "far");
        
	switch (int_status & AP3426_PLS_BOTH_ACTIVE) {
		case AP3426_PLS_PXY_ACTIVE:
			ap3426_pls_report_dps(pobj, pls->input);
			break;
		case AP3426_PLS_ALPS_ACTIVE:
			ap3426_pls_report_dls(adata, pls->input);
			break;
		case AP3426_PLS_BOTH_ACTIVE:
			ap3426_pls_report_dps(pobj, pls->input);
			ap3426_pls_report_dls(adata, pls->input);
			break;
		default:
			break;
	}
	enable_irq(pls->client->irq);
}


static irqreturn_t ap3426_pls_irq_handler(int irq, void *dev_id)
{
	ap3426_pls_t *pls = (ap3426_pls_t *)dev_id;

	disable_irq_nosync(pls->client->irq);
	queue_work(pls->ltr_work_queue,&pls->work); 
	return IRQ_HANDLED;
}

static int ap3426_pls_probe(struct i2c_client *client, const struct i2c_device_id *id)
{
	int err = 0;
	int val;
	struct input_dev *input_dev;
	ap3426_pls_t *pls;

	

	if (!client)
		return -ENODEV;
	
	wake_lock_init(&pls_dwork_wakelock, 
		WAKE_LOCK_SUSPEND, "prox_delayed_work");

	pr_log("addr = 0x%x, name = %s\n", (u32)client->addr, client->name);

	if (!i2c_check_functionality(client->adapter, I2C_FUNC_I2C)) {
		pr_err("functionality check failed\n");
		err = -ENODEV;
		goto exit_check_functionality_failed;
	}

	pls = kzalloc(sizeof(ap3426_pls_t), GFP_KERNEL);
	if (!pls) {
		pr_err("request memory failed\n");
		err= -ENOMEM;
		goto exit_request_memory_failed;
	}

	i2c_set_clientdata(client, pls);
	pls->client = client;
	spin_lock_init(&pls->irq_lock); 
	this_client = client;

	

	
	err = ap3426_pls_reg_init();
	if (err < 0) {
		pr_err("device init failed\n");
		goto exit_device_init_failed;
	}

	
	err = misc_register(&ap3426_pls_device);
	if (err) {
		pr_err("ap3426_pls_device register failed\n");
		goto exit_device_register_failed;
	}

	
	input_dev = input_allocate_device();
	if (!input_dev) {
		pr_err("input allocate device failed\n");
		err = -ENOMEM;
		goto exit_input_dev_allocate_failed;
	}

	pls->input = input_dev;

	input_dev->name = AP3426_PLS_INPUT_DEV;
	input_dev->phys  = AP3426_PLS_INPUT_DEV;
	input_dev->id.bustype = BUS_I2C;
	input_dev->dev.parent = &client->dev;
	input_dev->id.vendor = 0x0001;
	input_dev->id.product = 0x0001;
	input_dev->id.version = 0x0010;


	__set_bit(EV_ABS, input_dev->evbit);	
	
	input_set_abs_params(input_dev, ABS_DISTANCE, 0, 1, 0, 0);
	
	input_set_abs_params(input_dev, ABS_MISC, 0, 100001, 0, 0);

	err = input_register_device(input_dev);
	if (err < 0) {
	    pr_err("input device regist failed\n");
	    goto exit_input_register_failed;
	}

	ap3426_pls_report_init();
	
	
	INIT_WORK(&pls->work, ap3426_pls_work);
	pls->ltr_work_queue = create_singlethread_workqueue(AP3426_PLS_DEVICE);	 
	if (!pls->ltr_work_queue) {
		pr_err("create_singlethread_workqueue failed!\n");
		goto exit_create_singlethread_workqueue_failed;
	}

#ifdef CONFIG_HAS_EARLYSUSPEND	
	
	pls->ltr_early_suspend.level = EARLY_SUSPEND_LEVEL_BLANK_SCREEN + 1;
	pls->ltr_early_suspend.suspend = ap3426_pls_early_suspend;
	pls->ltr_early_suspend.resume = ap3426_pls_early_resume;
	register_early_suspend(&pls->ltr_early_suspend);
#endif

	
	if (client->dev.of_node) {
		if (of_property_read_u32(client->dev.of_node, "gpio-irq-pin", &val)) {
			pr_err("not found irq gpio config!\n");
			goto irq_request_err;
		}
	} else {
		pr_err("not found dev node !\n");
		goto irq_request_err;
	}
	pls->gpio = val;
	
	pr_log("found gpio %d\n", pls->gpio);

#if 1
	err = gpio_request(pls->gpio, "ALS_PS_INT");
	if (err < 0)
	   pr_err("failed to request GPIO: %d, ERRNO: %d\n", pls->gpio, err);
	gpio_direction_input(pls->gpio);
	client->irq = gpio_to_irq(pls->gpio);

	if (client->irq > 0) {
		err = request_irq(client->irq, ap3426_pls_irq_handler, 
				IRQ_TYPE_LEVEL_LOW, client->name, pls);
		if (err < 0) {
			pr_err("IRQ setup failed %d\n", err);
			goto irq_request_err;
		}
	}
	pr_log("irq %d %s\n", client->irq, pls->irq_disabled ? "disabled" : "enabled");
#endif

	err = ap3426_pls_create_sysfs(client);
	if (err)
		pr_warn("create sysfs failed !\n");
	#if 0
	
	ap3426_pls_read_data(0x02, &data);
	pr_log("0x02: %x\n", data);
	data |= 0x88;
	ap3426_pls_write_data(0x02, data);
	ap3426_pls_read_data(0x02, &data);
	pr_log("0x02: %x (new)\n", data);
	
	#endif
	
	pr_debug("Probe Success !\n");

	return 0;

irq_request_err:
#ifdef CONFIG_HAS_EARLYSUSPEND		
	unregister_early_suspend(&pls->ltr_early_suspend);
#endif
exit_create_singlethread_workqueue_failed:
	destroy_workqueue(pls->ltr_work_queue); 
exit_input_register_failed:
	input_free_device(input_dev);
	misc_deregister(&ap3426_pls_device);
exit_device_register_failed:	
exit_input_dev_allocate_failed:
exit_device_init_failed:
	kfree(pls);	
exit_request_memory_failed:
exit_check_functionality_failed:
	wake_lock_destroy(&pls_dwork_wakelock);
	
	pr_err("Probe Failed !\n");
	return err;
}

static int ap3426_pls_remove(struct i2c_client *client)
{
	ap3426_pls_t *ap3426_pls = i2c_get_clientdata(client);

	printk("%s\n", __func__);

	
	flush_workqueue(ap3426_pls->ltr_work_queue);
	destroy_workqueue(ap3426_pls->ltr_work_queue); 

#ifdef CONFIG_HAS_EARLYSUSPEND
	
	unregister_early_suspend(&ap3426_pls->ltr_early_suspend);
#endif
	misc_deregister(&ap3426_pls_device);
	
	input_unregister_device(ap3426_pls->input);
	input_free_device(ap3426_pls->input);
	
	kfree(ap3426_pls);
	ap3426_pls = NULL;
	 this_client = NULL;

	wake_lock_destroy(&pls_dwork_wakelock);

	return 0;
}

static const struct i2c_device_id ap3426_pls_id[] = {
	{ AP3426_PLS_DEVICE, 0},
	{ }
};

MODULE_DEVICE_TABLE(i2c_ap3426, ap3426_pls_id);

#ifdef CONFIG_OF
static struct of_device_id ap3426_pls_of_match_table[] = {
	{ .compatible = "Dyna,ap3426", },
	{ },
};

MODULE_DEVICE_TABLE(of, ap3426_pls_of_match_table);
#endif
static struct i2c_driver ap3426_pls_driver = {
    .driver = {
        .name  = AP3426_PLS_DEVICE,
#ifdef CONFIG_OF		
		.of_match_table = ap3426_pls_of_match_table,		
#endif
		.owner = THIS_MODULE,
    },
	.probe      = ap3426_pls_probe,
	.remove     = ap3426_pls_remove,
	.id_table = ap3426_pls_id,
};

static int __init ap3426_pls_init(void)
{
	return i2c_add_driver(&ap3426_pls_driver);
}

static void __exit ap3426_pls_exit(void)
{
	i2c_del_driver(&ap3426_pls_driver);
}

module_init(ap3426_pls_init);
module_exit(ap3426_pls_exit);
