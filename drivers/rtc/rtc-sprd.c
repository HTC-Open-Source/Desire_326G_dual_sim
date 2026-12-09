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
#include <linux/err.h>
#include <linux/rtc.h>
#include <linux/platform_device.h>
#include <mach/adi.h>
#include <mach/irqs.h>
#include <linux/delay.h>
#include <mach/hardware.h>
#include <asm/bitops.h>
#include <linux/clkdev.h>
#include <mach/regulator.h>
#include <linux/regulator/consumer.h>
#include <linux/clk.h>
#include <linux/wakelock.h>
#include <linux/of.h>

#ifdef CONFIG_ARCH_SC8825
#define RTC_BASE (SPRD_MISC_BASE + 0x80)
#else
#ifdef CONFIG_OF
static unsigned int RTC_BASE;
#else
#define RTC_BASE (SPRD_MISC_BASE + 0x8080)
#endif
#endif

#define ANA_RTC_SEC_CNT                 (RTC_BASE + 0x00)
#define ANA_RTC_MIN_CNT                 (RTC_BASE + 0x04)
#define ANA_RTC_HOUR_CNT                (RTC_BASE + 0x08)
#define ANA_RTC_DAY_CNT                 (RTC_BASE + 0x0C)
#define ANA_RTC_SEC_UPDATE              (RTC_BASE + 0x10)
#define ANA_RTC_MIN_UPDATE              (RTC_BASE + 0x14)
#define ANA_RTC_HOUR_UPDATE             (RTC_BASE + 0x18)
#define ANA_RTC_DAY_UPDATE              (RTC_BASE + 0x1C)
#define ANA_RTC_SEC_ALM                 (RTC_BASE + 0x20)
#define ANA_RTC_MIN_ALM                 (RTC_BASE + 0x24)
#define ANA_RTC_HOUR_ALM                (RTC_BASE + 0x28)
#define ANA_RTC_DAY_ALM                 (RTC_BASE + 0x2C)
#define ANA_RTC_INT_EN                  (RTC_BASE + 0x30)
#define ANA_RTC_INT_RSTS                (RTC_BASE + 0x34)
#define ANA_RTC_INT_CLR                 (RTC_BASE + 0x38)
#define ANA_RTC_INT_MSK                 (RTC_BASE + 0x3C)
#define ANA_RTC_SPG_VALUE		(RTC_BASE + 0x50)
#define ANA_RTC_SPG_UPD			(RTC_BASE + 0x54)
#if defined(CONFIG_ARCH_SCX35) || defined(CONFIG_ARCH_SC7710)
#define ANA_RTC_AUX_SEC_ALM		(RTC_BASE + 0x60)
#define ANA_RTC_AUX_MIN_ALM		(RTC_BASE + 0x64)
#define ANA_RTC_AUX_HOUR_ALM		(RTC_BASE + 0x68)
#define ANA_RTC_AUX_DAY_ALM		(RTC_BASE + 0x6C)
#define RTC_AUXALM_BIT		BIT(6)
#endif
#define RTC_SEC_BIT                 BIT(0)        
#define RTC_MIN_BIT                 BIT(1)        
#define RTC_HOUR_BIT                BIT(2)        
#define RTC_DAY_BIT                 BIT(3)        
#define RTC_ALARM_BIT               BIT(4)        
#define RTCCTL_HOUR_FMT_SEL         BIT(5)        
#define RTC_AUX_ALARM_BIT		BIT(6)	      
#define RTC_SPG_BIT			BIT(7)	      
#define RTC_SEC_ACK_BIT             BIT(8)        
#define RTC_MIN_ACK_BIT             BIT(9)        
#define RTC_HOUR_ACK_BIT            BIT(10)        
#define RTC_DAY_ACK_BIT             BIT(11)        
#define RTC_SEC_ALM_ACK_BIT         BIT(12)        
#define RTC_MIN_ALM_ACK_BIT         BIT(13)        
#define RTC_HOUR_ALM_ACK_BIT        BIT(14)        
#define RTC_DAY_ALM_ACK_BIT         BIT(15)        

#define RTC_UPD_TIME_MASK (RTC_SEC_ACK_BIT | RTC_MIN_ACK_BIT | RTC_HOUR_ACK_BIT | RTC_DAY_ACK_BIT)
#define RTC_INT_ALL_MSK (0xFFFF&(~(BIT(5)|BIT(6)|BIT(7))))

#define RTC_ALM_TIME_MASK (RTC_SEC_ALM_ACK_BIT | RTC_MIN_ALM_ACK_BIT | RTC_HOUR_ALM_ACK_BIT | RTC_DAY_ALM_ACK_BIT)


#define RTC_SEC_MASK 0x3F
#define RTC_MIN_MASK 0x3F
#define RTC_HOUR_MASK 0x1F
#define RTC_DAY_MASK 0xFFFF

#define SPRD_RTC_GET_MAX 10
#define SPRD_RTC_SET_MAX 150
#define SPRD_RTC_UNLOCK	0xa5
#define SPRD_RTC_ALM_UNLOCK		(0xa5)
#define SPRD_RTC_LOCK	(~SPRD_RTC_UNLOCK)
#define SPRD_RTC_ALM_LOCK		(0xff & (~SPRD_RTC_ALM_UNLOCK))
#define SPRD_RTC_ALMLOCK_MASK		(0xff)

#define SPRD_RTC_POWEROFF_ALARM		(0x1 << 8)
#define SPRD_RTC_POWERDOWN_RESET	(0x1 << 9)

#define CLEAR_RTC_INT(mask) \
	do{ sci_adi_raw_write(ANA_RTC_INT_CLR, mask); \
		while(sci_adi_read(ANA_RTC_INT_RSTS) & mask); \
	}while(0)

#define	  SPRD_ANA_BASE 	   (SPRD_MISC_BASE + 0x600)
#define   ANA_REG_BASE         SPRD_ANA_BASE   
#define   ANA_AGEN              (ANA_REG_BASE + 0x00)

#define RTC_POWERDOWN_VAL	0xA596
#define RTC_RST_CLEAN_VAL	0xFF
#define ANA_RTC_RST2	(ANA_CTL_GLB_BASE + 0x164)
#define ANA_RTC_RST1	(ANA_CTL_GLB_BASE + 0x160)

static ssize_t sprd_show_caliberate(struct device *dev,
				    struct device_attribute *attr, char *buf);

#define SPRD_CALIBERATE_ATTR_RO(_name)                         \
{                                       \
	.attr = { .name = #_name, .mode = S_IRUGO, },  \
	.show = sprd_show_caliberate,                  \
}
static struct device_attribute sprd_caliberate[] = {
	SPRD_CALIBERATE_ATTR_RO(default_time),
};
static unsigned long secs_start_year_to_1970;
struct sprd_rtc_data{
	struct rtc_device *rtc;
	unsigned int irq_no;
	struct clk *clk;
	struct regulator *regulator;
};
static struct sprd_rtc_data *rtc_data;
static struct wake_lock rtc_wake_lock;
static struct wake_lock rtc_interrupt_wake_lock;

static inline unsigned get_sec(void)
{
	return sci_adi_read(ANA_RTC_SEC_CNT) & RTC_SEC_MASK;
}
static inline unsigned get_min(void)
{
	return sci_adi_read(ANA_RTC_MIN_CNT) & RTC_MIN_MASK;
}
static inline unsigned get_hour(void)
{
	return sci_adi_read(ANA_RTC_HOUR_CNT) & RTC_HOUR_MASK;
}
static inline unsigned get_day(void)
{
	return sci_adi_read(ANA_RTC_DAY_CNT) & RTC_DAY_MASK;
}

#if defined(CONFIG_ARCH_SCX35) || defined(CONFIG_ARCH_SC7710)
static unsigned long sprd_rtc_get_sec(void)
{
	unsigned sec, min, hour, day;
	unsigned second = 0;

	sec = get_sec();
	min = get_min();
	hour = get_hour();
	day = get_day();

	second = ((((day*24) + hour)*60 + min)*60 + sec);

	return second;
}
#else
static unsigned long sprd_rtc_get_sec(void)
{
	unsigned sec, min, hour, day;
	unsigned first = 0, second = 0;
	int i = 0;
	do{
		sec = get_sec();
		min = get_min();
		hour = get_hour();
		day = get_day();

		second = ((((day*24) + hour)*60 + min)*60 + sec);
		if((second - first) == 0)
			break;
		first = second;

		i++;
	}while(i < SPRD_RTC_GET_MAX);

	return first;
}
#endif
static int sprd_rtc_set_sec(unsigned long secs)
{
	unsigned sec, min, hour, day;
	unsigned set_mask = 0, int_rsts;
	unsigned long temp;
	int i = 0;

	sec = secs % 60;
	temp = (secs - sec)/60;
	min = temp%60;
	temp = (temp - min)/60;
	hour = temp%24;
	temp = (temp - hour)/24;
	day = temp;


	sci_adi_set(ANA_RTC_INT_CLR, RTC_UPD_TIME_MASK);

	if(sec != get_sec()){
		sci_adi_raw_write(ANA_RTC_SEC_UPDATE, sec);
		set_mask |= RTC_SEC_ACK_BIT;
	}
	if(min != get_min()){
		sci_adi_raw_write(ANA_RTC_MIN_UPDATE, min);
		set_mask |= RTC_MIN_ACK_BIT;
	}
	if(hour != get_hour()){
		sci_adi_raw_write(ANA_RTC_HOUR_UPDATE, hour);
		set_mask |= RTC_HOUR_ACK_BIT;
	}
	if(day != get_day()){
		sci_adi_raw_write(ANA_RTC_DAY_UPDATE, day);
		set_mask |= RTC_DAY_ACK_BIT;
	}


	do{
		int_rsts = sci_adi_read(ANA_RTC_INT_RSTS) & RTC_UPD_TIME_MASK;

		if(set_mask == int_rsts)
			break;

		if(i < SPRD_RTC_SET_MAX){
			msleep(1);
			i++;
		}else{
			return 1;
		}
	}while(1);
	sci_adi_set(ANA_RTC_INT_CLR, RTC_UPD_TIME_MASK);

	return 0;
}

static inline unsigned long sprd_rtc_get_alarm_sec(void)
{
	unsigned sec, min, hour, day;
	day = sci_adi_read(ANA_RTC_DAY_ALM) & RTC_DAY_MASK;
	hour = sci_adi_read(ANA_RTC_HOUR_ALM) & RTC_HOUR_MASK;
	min = sci_adi_read(ANA_RTC_MIN_ALM) & RTC_MIN_MASK;
	sec = sci_adi_read(ANA_RTC_SEC_ALM) & RTC_SEC_MASK;

	return ((((day*24) + hour)*60 + min)*60 + sec);
}
static int sprd_rtc_set_alarm_sec(unsigned long secs)
{
	unsigned sec, min, hour, day;
	unsigned long temp;
	unsigned set_mask = 0, int_rsts;
	int i = 0;

	sec = secs % 60;
	temp = (secs - sec)/60;
	min = temp%60;
	temp = (temp - min)/60;
	hour = temp%24;
	temp = (temp - hour)/24;
	day = temp;

	sci_adi_set(ANA_RTC_INT_CLR, RTC_ALM_TIME_MASK);


	sci_adi_raw_write(ANA_RTC_SEC_ALM, sec);
	set_mask |= RTC_SEC_ALM_ACK_BIT;

	sci_adi_raw_write(ANA_RTC_MIN_ALM, min);
	set_mask |= RTC_MIN_ALM_ACK_BIT;

	sci_adi_raw_write(ANA_RTC_HOUR_ALM, hour);
	set_mask |= RTC_HOUR_ALM_ACK_BIT;

	sci_adi_raw_write(ANA_RTC_DAY_ALM, day);
	set_mask |= RTC_DAY_ALM_ACK_BIT;


	do{
		int_rsts = sci_adi_read(ANA_RTC_INT_RSTS) & RTC_ALM_TIME_MASK;

		if(set_mask == int_rsts)
			break;

		if(i < SPRD_RTC_SET_MAX){
			msleep(1);
			i++;
		}else{
			return 1;
		}
	}while(1);
	sci_adi_set(ANA_RTC_INT_CLR, RTC_ALM_TIME_MASK);

	return 0;
}

static int sprd_rtc_read_alarm(struct device *dev,
		struct rtc_wkalrm *alrm)
{
	unsigned long secs = sprd_rtc_get_alarm_sec();

	secs = secs + secs_start_year_to_1970;
	rtc_time_to_tm(secs, &alrm->time);

	alrm->enabled = !!(sci_adi_read(ANA_RTC_INT_EN) & RTC_ALARM_BIT);
	alrm->pending = !!(sci_adi_read(ANA_RTC_INT_RSTS) & RTC_ALARM_BIT);

	return 0;
}

#if defined(CONFIG_ARCH_SCX35) || defined(CONFIG_ARCH_SC7710)
#if 0
static inline unsigned long sprd_rtc_get_aux_alarm_sec(void)
{
	unsigned sec, min, hour, day;

	day = sci_adi_read(ANA_RTC_AUX_DAY_ALM) & RTC_DAY_MASK;
	hour = sci_adi_read(ANA_RTC_AUX_HOUR_ALM) & RTC_HOUR_MASK;
	min = sci_adi_read(ANA_RTC_AUX_MIN_ALM) & RTC_MIN_MASK;
	sec = sci_adi_read(ANA_RTC_AUX_SEC_ALM) & RTC_SEC_MASK;

	return ((((day*24) + hour)*60 + min)*60 + sec);
}
static int sprd_rtc_set_aux_alarm_sec(unsigned long secs)
{
	unsigned sec, min, hour, day;
	unsigned long temp;

	sec = secs % 60;
	temp = (secs - sec)/60;
	min = temp%60;
	temp = (temp - min)/60;
	hour = temp%24;
	temp = (temp - hour)/24;
	day = temp;

	sci_adi_set(ANA_RTC_INT_CLR, RTC_AUXALM_BIT);

	sci_adi_raw_write(ANA_RTC_AUX_SEC_ALM, sec);

	sci_adi_raw_write(ANA_RTC_AUX_MIN_ALM, min);

	sci_adi_raw_write(ANA_RTC_AUX_HOUR_ALM, hour);

	sci_adi_raw_write(ANA_RTC_AUX_DAY_ALM, day);

	return 0;
}

static int sprd_rtc_read_aux_alarm(struct device *dev,
		struct rtc_wkalrm *alrm)
{
	unsigned long secs = sprd_rtc_get_aux_alarm_sec();

	secs = secs + secs_start_year_to_1970;
	rtc_time_to_tm(secs, &alrm->time);

	alrm->enabled = !!(sci_adi_read(ANA_RTC_INT_EN) & RTC_AUXALM_BIT);
	alrm->pending = !!(sci_adi_read(ANA_RTC_INT_RSTS) & RTC_AUXALM_BIT);

	return 0;
}
#endif
#endif

static int sprd_rtc_set_alarm(struct device *dev,
		struct rtc_wkalrm *alrm)
{
	unsigned long secs;
	unsigned temp;
	unsigned long read_secs;
	unsigned int spg_val;
	int i = 0,n;

	sci_adi_raw_write(ANA_RTC_INT_CLR, RTC_ALARM_BIT);

	if(alrm->enabled){
		rtc_tm_to_time(&alrm->time, &secs);
		if(secs < secs_start_year_to_1970)
			return -1;

		
		temp = sci_adi_read(ANA_RTC_INT_EN);
		temp |= RTC_ALARM_BIT;
		sci_adi_raw_write(ANA_RTC_INT_EN, temp);

		secs = secs - secs_start_year_to_1970;
		wake_lock(&rtc_wake_lock);
		n = 2;
		while(sprd_rtc_set_alarm_sec(secs)!=0&&(n--)>0);
		do {
			if(i!=0){
				n = 2;
				while(sprd_rtc_set_alarm_sec(secs)!=0&&(n--)>0);
			}
			read_secs = sprd_rtc_get_alarm_sec();
			msleep(1);
			i++;
		}while(read_secs != secs && i < SPRD_RTC_SET_MAX);
		
		spg_val = sci_adi_read((unsigned long)ANA_RTC_SPG_VALUE);
		spg_val &= (~(SPRD_RTC_ALMLOCK_MASK | SPRD_RTC_POWEROFF_ALARM));
		spg_val |= SPRD_RTC_ALM_UNLOCK;
		sci_adi_raw_write((unsigned long)ANA_RTC_SPG_UPD, spg_val);
		wake_unlock(&rtc_wake_lock);
	}else{
		
		sci_adi_clr(ANA_RTC_INT_EN, RTC_ALARM_BIT);
		spg_val = sci_adi_read((unsigned long)ANA_RTC_SPG_VALUE);
		spg_val &= (~(SPRD_RTC_ALMLOCK_MASK | SPRD_RTC_POWEROFF_ALARM));
		spg_val |= SPRD_RTC_ALM_LOCK;
		sci_adi_raw_write((unsigned long)ANA_RTC_SPG_UPD, spg_val);
		msleep(150);
	}

	return 0;
}


static int sprd_rtc_read_time(struct device *dev,
		struct rtc_time *tm)
{
	unsigned long secs = sprd_rtc_get_sec();
	int n =2;
	if(secs > 0x7f000000){
		while(sprd_rtc_set_sec(0)!=0&&(n--)>0);

		secs = 0;
	}
	secs = secs + secs_start_year_to_1970;
	if(secs > 0x7f000000){
		secs = secs_start_year_to_1970;
		n =2;
		while(sprd_rtc_set_sec(0)!=0&&(n--)>0);
	}
	rtc_time_to_tm(secs, tm);
	return 0;
}

static int sprd_rtc_set_time(struct device *dev,
		struct rtc_time *tm)
{
	unsigned long secs;
	int n=2;
	rtc_tm_to_time(tm, &secs);
	if(secs < secs_start_year_to_1970)
		return -1;
	secs = secs - secs_start_year_to_1970;
	while(sprd_rtc_set_sec(secs)!=0&&(n--)>0);
	return 0;
}

static int sprd_rtc_set_mmss(struct device *dev, unsigned long secs)
{
	int n=2;
	if(secs < secs_start_year_to_1970)
		return -1;
	secs = secs - secs_start_year_to_1970;
	while(sprd_rtc_set_sec(secs)!=0&&(n--)>0);
	return 0;
}

#if defined(CONFIG_ADIE_SC2723) || defined(CONFIG_ADIE_SC2723S)
static int sprd_rtc_check_power_down(struct device *dev)
{
	int rst_value;
	int ret;
	unsigned long secs;
	struct rtc_time tm;

	rst_value = sci_adi_read(ANA_RTC_RST2);
	if(rst_value == RTC_POWERDOWN_VAL){
		sci_adi_raw_write(ANA_RTC_RST1, RTC_RST_CLEAN_VAL);
		printk("RTC power down and reset RTC time!\n");
		secs = mktime(CONFIG_RTC_START_YEAR, 1, 1, 0, 0, 0);
		rtc_time_to_tm(secs, &tm);
		if((ret = sprd_rtc_set_time(dev,&tm)) < 0)
			return ret;
	}
	return 0;
}
#else
static int sprd_check_current_time(void)
{
	unsigned long secs;
	struct rtc_time tm;

	secs = sprd_rtc_get_sec();
	secs = secs + secs_start_year_to_1970;
	rtc_time_to_tm(secs, &tm);

	rtc_tm_to_time(&tm, &secs);
	if ((secs < secs_start_year_to_1970) || (secs > 0x7f000000))
		return -1;
	else
		return 0;
}

static int sprd_rtc_check_power_down(struct device *dev)
{
	unsigned int spg_val;
	unsigned long secs;
	struct rtc_time tm;
	unsigned int_stat = 0;
	int ret = 0, cnt = 0;

	spg_val = sci_adi_read((unsigned long)ANA_RTC_SPG_VALUE);
	if (((spg_val & SPRD_RTC_POWERDOWN_RESET) == 0) ||
		sprd_check_current_time()) {
		pr_info("RTC power down and reset RTC time!!\n");
		secs = mktime(CONFIG_RTC_START_YEAR, 1, 1, 0, 0, 0);
		rtc_time_to_tm(secs, &tm);
		if ((ret = sprd_rtc_set_time(dev,&tm)) < 0)
			return ret;

		spg_val |= SPRD_RTC_POWERDOWN_RESET;
		sci_adi_raw_write((unsigned long)ANA_RTC_SPG_UPD, spg_val);
		
		do {
			int_stat = sci_adi_read((unsigned long)ANA_RTC_INT_RSTS) & RTC_SPG_BIT;
			if (RTC_SPG_BIT == int_stat)
				break;
			msleep(10);
		} while (cnt++ < SPRD_RTC_SET_MAX);

		if (cnt >= SPRD_RTC_SET_MAX){
			pr_err("reset RTC time error.\n");
			ret = -EBUSY;
		}
	}
	return ret;
}
#endif

static int sprd_rtc_proc(struct device *dev, struct seq_file *seq)
{
	struct platform_device *plat_dev = to_platform_device(dev);

	seq_printf(seq, "sprd_rtc\t: yes\n");
	seq_printf(seq, "id\t\t: %d\n", plat_dev->id);

	return 0;
}
void rtc_aie_update_irq(void *private);
static irqreturn_t rtc_interrupt_handler(int irq, void *dev_id)
{
	struct rtc_device *rdev = dev_id;

	printk(" RTC ***** interrupt happen\n");
	
	wake_lock_timeout(&rtc_interrupt_wake_lock,2*HZ);
	rtc_aie_update_irq(rdev);
	CLEAR_RTC_INT(RTC_INT_ALL_MSK);
	return IRQ_HANDLED;
}
static ssize_t sprd_show_caliberate(struct device *dev,
				    struct device_attribute *attr, char *buf)
{
	ssize_t retval;
	retval = sprintf(buf, "%lu\n", secs_start_year_to_1970);
	return retval;
}

static int sprd_creat_caliberate_attr(struct device dev)
{
	int i, rc;

	for (i = 0; i < ARRAY_SIZE(sprd_caliberate); i++) {
		rc = device_create_file(&dev, &sprd_caliberate[i]);
		if (rc)
			goto sprd_attrs_failed;
	}
	goto sprd_attrs_succeed;

sprd_attrs_failed:
	while (i--)
		device_remove_file(&dev, &sprd_caliberate[i]);

sprd_attrs_succeed:
	return rc;
}

static int sprd_remove_caliberate_attr(struct device dev)
{
	int i;

	for (i = 0; i < ARRAY_SIZE(sprd_caliberate); i++) {
		device_remove_file(&dev, &sprd_caliberate[i]);
	}
	return 0;
}

static int sprd_rtc_open(struct device *dev)
{
	int temp = 0;
	
	temp = sci_adi_read(ANA_RTC_INT_EN);
	temp |= RTC_ALARM_BIT;
	sci_adi_raw_write(ANA_RTC_INT_EN, temp);

	return 0;
}

static const struct rtc_class_ops sprd_rtc_ops = {
	.open = sprd_rtc_open,
	.proc = sprd_rtc_proc,
	.read_time = sprd_rtc_read_time,
	.read_alarm = sprd_rtc_read_alarm,
	.set_time = sprd_rtc_set_time,
	.set_alarm = sprd_rtc_set_alarm,
	.set_mmss = sprd_rtc_set_mmss,
};

static int sprd_rtc_probe(struct platform_device *plat_dev)
{
	int err = -ENODEV;
	struct resource *res;
	int ret = 0;
#ifdef CONFIG_OF
	res = platform_get_resource(plat_dev, IORESOURCE_MEM, 0);
	if(!res){
		dev_err(&plat_dev->dev, "No reg of property specified\n");
		return -ENODEV;
	}

	RTC_BASE = res->start;
#endif
	
	sci_adi_clr(ANA_RTC_INT_EN, 0xffff);
	sci_adi_set(ANA_RTC_INT_CLR, 0xffff);

	rtc_data = kzalloc(sizeof(*rtc_data), GFP_KERNEL);
	if(IS_ERR(rtc_data)){
		err = PTR_ERR(rtc_data);
		return err;
	};

	
	rtc_data->clk = clk_get(&plat_dev->dev, "ext_32k");
	if (IS_ERR(rtc_data->clk)) {
		err = PTR_ERR(rtc_data->clk);
		goto kfree_data;
	}

	err = clk_prepare_enable(rtc_data->clk);
	if (err < 0)
		goto put_clk;

	CLEAR_RTC_INT(RTC_INT_ALL_MSK);
	device_init_wakeup(&plat_dev->dev, 1);
	rtc_data->rtc = rtc_device_register("sprd_rtc", &plat_dev->dev,
			&sprd_rtc_ops, THIS_MODULE);
	if (IS_ERR(rtc_data->rtc)) {
		err = PTR_ERR(rtc_data->rtc);
		goto disable_clk;
	}

	res = platform_get_resource(plat_dev, IORESOURCE_IRQ, 0);
	if(unlikely(!res)) {
		dev_err(&plat_dev->dev, "no irq resource specified\n");
		goto unregister_rtc;
	}
	rtc_data->irq_no = res->start;

	platform_set_drvdata(plat_dev, rtc_data);

	ret = request_irq(rtc_data->irq_no, rtc_interrupt_handler, 0, "sprd_rtc", rtc_data->rtc);
	if(ret){
		printk(KERN_ERR "RTC regist irq error\n");
		return ret;
	}
	sprd_creat_caliberate_attr(rtc_data->rtc->dev);

	sprd_rtc_check_power_down(&plat_dev->dev);
	return 0;

unregister_rtc:
	rtc_device_unregister(rtc_data->rtc);
disable_clk:
	clk_disable_unprepare(rtc_data->clk);
put_clk:
	clk_put(rtc_data->clk);
kfree_data:
	kfree(rtc_data);
	return err;
}

static int sprd_rtc_remove(struct platform_device *plat_dev)
{
	struct sprd_rtc_data *rtc_data = platform_get_drvdata(plat_dev);
	sprd_remove_caliberate_attr(rtc_data->rtc->dev);
	rtc_device_unregister(rtc_data->rtc);
	clk_disable_unprepare(rtc_data->clk);
	clk_put(rtc_data->clk);
	kfree(rtc_data);

	return 0;
}

static struct of_device_id sprd_rtc_match_table[] = {
	{ .compatible = "sprd,rtc", },
	{ },
};
static struct platform_driver sprd_rtc_driver = {
	.probe	= sprd_rtc_probe,
	.remove = sprd_rtc_remove,
	.driver = {
		.name = "sprd_rtc",
		.owner = THIS_MODULE,
		.of_match_table = of_match_ptr(sprd_rtc_match_table),
	},
};

static int __init sprd_rtc_init(void)
{
	int err;

	wake_lock_init(&rtc_wake_lock, WAKE_LOCK_SUSPEND, "rtc");
	wake_lock_init(&rtc_interrupt_wake_lock, WAKE_LOCK_SUSPEND, "rtc_interrupt");

	if ((err = platform_driver_register(&sprd_rtc_driver))) {
		wake_lock_destroy(&rtc_wake_lock);
		wake_lock_destroy(&rtc_interrupt_wake_lock);
		return err;
	}

	if(CONFIG_RTC_START_YEAR > 1970)
		secs_start_year_to_1970 = mktime(CONFIG_RTC_START_YEAR, 1, 1, 0, 0, 0);
	else
		secs_start_year_to_1970 = mktime(1970, 1, 1, 0, 0, 0);

	return 0;
}

static void __exit sprd_rtc_exit(void)
{
	platform_driver_unregister(&sprd_rtc_driver);
	wake_lock_destroy(&rtc_interrupt_wake_lock);
	wake_lock_destroy(&rtc_wake_lock);
}

MODULE_AUTHOR("Mark Yang <markyang@spreadtrum.com");
MODULE_DESCRIPTION("RTC driver/device");
MODULE_LICENSE("GPL");

module_init(sprd_rtc_init);
module_exit(sprd_rtc_exit);
