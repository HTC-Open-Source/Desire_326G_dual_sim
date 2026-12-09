/*****************************************************************************
* Copyright(c) O2Micro, 2013. All rights reserved.
*	
* O2Micro OZ8806 battery gauge driver
* File: OZ8806_battery.c

* Author: Eason.yuan
* $Source: /data/code/CVS
* $Revision: 4.00.01 $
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
#include <linux/init.h>
#include <linux/slab.h>
#include <linux/interrupt.h>
#include <linux/platform_device.h>
#include <linux/i2c.h>
#include <linux/workqueue.h>
#include <linux/delay.h>
#include <linux/jiffies.h>
#include <linux/fs.h>
#include <linux/suspend.h>
#include <mach/gpio.h>
#include <linux/power_supply.h>

#include <linux/string.h>
#include <asm/irq.h>

#include <linux/delay.h>
#include <linux/fs.h>
#include <linux/syscalls.h>
#include <linux/string.h>
#include <linux/of_device.h>
#include <linux/of_address.h>
#include <linux/of_gpio.h>

#include <linux/miscdevice.h>
#include <asm/io.h>
#include <asm/uaccess.h>

#include <linux/version.h>
#include <linux/module.h>
#include <linux/proc_fs.h>
#include <linux/mm.h>

#include <mach/adc.h>
#include <linux/reboot.h>

#include <linux/timer.h>
#include <mach/hardware.h>
#include <mach/sci.h>
#include <mach/sci_glb_regs.h>

#include "parameter.h"
#include "table.h"

#include <linux/wakelock.h>
#include "seaelf_charger.h"
#include "sprd_battery.h"
#ifdef CONFIG_HAS_EARLYSUSPEND
#include <linux/earlysuspend.h>
#endif

#ifdef BATTERY_DEBUG
#include <linux/debugfs.h>
static bool battery_level_hold = false;
static u8 stop_charge = 1;
#endif

#define BATTERY_INFO 1
#ifdef BATTERY_INFO
#define batt_dbg(fmt, args...) printk("[BATT]:"pr_fmt(fmt)"\n", ## args)
#else
#define batt_dbg(fmt, ...) do {} while(0)
#endif
extern config_data_t config_data;
extern int seaelf_set_vbus_current(int ilmt_ma);
extern int seaelf_set_chg_volt(int chgvolt_mv);
extern int seaelf_set_charger_current(int chg_ma);

static int oz_ilmt_work(void);

uint8_t overheat_stop_charge = 0;
uint8_t abnormal_temp_times = 0;
uint8_t temp_error_flag = 0;
uint8_t overheat = 0;

static u8 oz88106_suspend = 0;
extern uint8_t adapter_in_pre;

#define TEMPERATURE_CHECK

#ifdef TEMPERATURE_CHECK
struct wake_lock  battery_wake_lock;
#endif

extern int32_t oz8806_temp_read(int32_t *voltage);
extern int32_t one_latitude_table(int32_t number,one_latitude_data_t *data,int32_t value);




#define PROC_MEMSHARE_DIR         "memshare"
#define PROC_MEMSHARE_PHYADDR     "phymem_addr"
#define PROC_MEMSHARE_SIZE        "phymem_size"

#if 0
#define PAGE_ORDER                  0
#endif

#define PAGE_ORDER                  2   
										

#define PAGES_NUMBER     			4

struct proc_dir_entry *proc_memshare_dir ;
unsigned long kernel_memaddr = 0;
unsigned long pa_memaddr= 0;
unsigned long kernel_memsize= 0;

#define VERSION		   "2014.8.05"	


#define DEVICE_NAME	"OZ8806_REG"
#define OZ8806_MAGIC 12
#define OZ8806_IOCTL_RESETLANG 		_IO(OZ8806_MAGIC,0) 
#define OZ8806_IOCTL_GETLANG  		_IOR(OZ8806_MAGIC,1,int) 
#define OZ8806_IOCTL_SETLANG  		_IOW(OZ8806_MAGIC,2,int)
#define OZ8806_READ_INFO  			_IOR(OZ8806_MAGIC,3,int)
#define OZ8806_READ_CONFIG  		_IOR(OZ8806_MAGIC,4,int) 
#define OZ8806_READ_ADDR  			_IOR(OZ8806_MAGIC,5,int)
	
#define INTERVAL_NORMAL (30 * 1000)
#define INTERVAL_AC     (5 * 1000)
#define INTERVAL_FULL   (30 * 1000)
#define INTERVAL_ERROR  (5 * 1000)
#define INTERVAL_INIT	(4 * 1000)

#define BAT_HOT (50)
#define BAT_COLD (0)
#define BAT_HOT_RECOVERY (48)
#define BAT_COLD_RECOVERY (2)

#define BAT_WARM (40)
#define BAT_COOL (10)

#define BAT_TEMP_SHUTDOWN (68)

#define BATT_SUNWADA_ID_MAX (1000)  
#define BATT_SUNWADA_ID_MIN (800) 
#define BATT_TIANYU_ID_MAX  (1360) 
#define BATT_TIANYU_ID_MIN  (1100) 
#define BATT_REMOVED_SHUTDOWN_DELAY_MS (50)
#define BATT_FILER_DELAY (500)
#define BATT_DETECT_INTERBAL_MS (4 * 1000)
static u8 invalid_battery_id_count = 0;
static bool shutdown = false;

static int critical_alarm_vol_ptr[2] = {3100, 3100};
static int critical_low_batt_shutdown = 0;

static void sprdchg_timer_disable1(void);
static void sprdchg_timer_enable1(uint32_t cycles);
static uint16_t sprdchg_bat_adc_to_vol(uint16_t adcvalue);
static uint16_t sprdchg_adc_to_vol(uint16_t channel, int scale,
				   uint16_t adcvalue);

#define BATTERY_SHUTDOWN 1
static void shutdown_worker(struct work_struct *work);
static struct wake_lock batt_shutdown_wake_lock;
static struct delayed_work battery_detect_work;
static struct delayed_work shutdown_work;
int battery_type = 1;
struct mutex		batt_id_lock;

struct OZ8806_data 
{
	struct power_supply bat;
	struct delayed_work work;
	unsigned int interval;

	struct i2c_client	*myclient;
	struct mutex		update_lock;
	struct mutex		batt_info_lock;

	struct notifier_block pm_nb;		
	u8                  charging_source;
	u8                  overload;
	u8					overheat;
	u8                  ovp;
	u8					charging_enabled;
	struct early_suspend	early_suspend;
};

struct battery_info_reply {
	u32 batt_vol;
	s32 batt_temp;
	s32 batt_current;
	u32 level;
	u32 full_bat;
	u8 charging_source;
	u8 over_vchg;
	u8 temp_fault;
	u8 batt_id;
	u8 overload;
};

static struct battery_info_reply battery_info_last;


uint8_t charge_ok_status = 0;
static uint8_t charge_times = 0;
static uint8_t ac_charge_time_en =0;


int		fCurrMax = 0;
char	bILMT_ok = 0;
char	bILMT_inc = 0;

extern  int32_t o2_temp_delta ;
extern unsigned long o2_suspend_jiffies;
extern unsigned long o2_resume_jiffies;
extern uint8_t oz8806_in_suspend;


static struct OZ8806_data *the_OZ8806;


static enum power_supply_property oz8806_battery_props[] = {
	POWER_SUPPLY_PROP_STATUS,
	POWER_SUPPLY_PROP_PRESENT,
	POWER_SUPPLY_PROP_VOLTAGE_NOW,
	POWER_SUPPLY_PROP_CURRENT_NOW,
	POWER_SUPPLY_PROP_CAPACITY,
	POWER_SUPPLY_PROP_TECHNOLOGY,
	POWER_SUPPLY_PROP_HEALTH,
	POWER_SUPPLY_PROP_TEMP,
	POWER_SUPPLY_PROP_CHARGE_FULL_DESIGN,
	POWER_SUPPLY_PROP_CHARGE_NOW,
	POWER_SUPPLY_PROP_ENERGY_FULL_DESIGN,
	POWER_SUPPLY_PROP_ENERGY_NOW,
};
#if 0
static enum power_supply_property oz8806_ac_props[] = {
	POWER_SUPPLY_PROP_ONLINE,
};
#endif


static int proc_read_phymem_addr(char *page, char **start, off_t off, int count)
{
        return sprintf(page, "%08lx\n", __pa(kernel_memaddr));
}

static int proc_read_phymem_size(char *page, char **start, off_t off, int count)
{
        return sprintf(page, "%lu\n", kernel_memsize);
}

static int __init mm_init(void)
{
		int * addr;
		struct page *page;
		int i;

		
        proc_memshare_dir = proc_mkdir(PROC_MEMSHARE_DIR, NULL);
       
       

        
        kernel_memaddr =__get_free_pages(GFP_KERNEL, PAGE_ORDER);
        if(!kernel_memaddr)
        {
                pr_err("Allocate memory failure!\n");
        }
        else
        {
        		page = virt_to_page(kernel_memaddr );
				for(i = 0;i < (1 << PAGE_ORDER);i++)
				{
					SetPageReserved(page);
					page++;
				}
                kernel_memsize = PAGES_NUMBER * PAGE_SIZE;
                batt_dbg("Allocate memory success!. The phy mem addr=%08lx, size=%lu", __pa(kernel_memaddr), kernel_memsize);
        }
		pa_memaddr = __pa(kernel_memaddr);
		addr  = (int *)(kernel_memaddr);
		
		batt_dbg("Allocate memory  addr is %d!",*addr);
        return 0;
}

static void __exit mm_close(void)
{
        batt_dbg("The content written by user is: %s", (unsigned char *) kernel_memaddr);
        ClearPageReserved(virt_to_page(kernel_memaddr));
        free_pages(kernel_memaddr, PAGE_ORDER);
        remove_proc_entry(PROC_MEMSHARE_PHYADDR, proc_memshare_dir);
        remove_proc_entry(PROC_MEMSHARE_SIZE, proc_memshare_dir);
        remove_proc_entry(PROC_MEMSHARE_DIR, NULL);

        return;
}



static int oz8806_reg_open(struct inode *inode, struct file *file)
{
	
	
	
	return 0;
}     

static long oz8806_reg_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
	uint8_t data = 0;
	char buf[100];
	int ret;

	
	

	switch(cmd)
	{
		case OZ8806_IOCTL_GETLANG:		
			
			
		return data;

		case OZ8806_IOCTL_SETLANG:			
			
			ret = copy_from_user(buf, arg, 100);  
			batt_dbg("%s",buf);
			
		return 0;

		case OZ8806_READ_INFO:			
			
			ret = copy_to_user((int *)arg, batt_info, sizeof(bmu_data_t)); 
		return 0;

		case OZ8806_READ_CONFIG:
			
			
			
		return 0;

		case OZ8806_READ_ADDR:
		
		
		ret = copy_to_user((int *)arg, &pa_memaddr, 4); 
		
		return 0;

		default:
			return -EINVAL;
	}
}

static int oz8806_reg_close(struct inode *inode, struct file *file)
{
	return 0;
}


static struct file_operations dev_fops = {
	.owner	=	THIS_MODULE,
	.unlocked_ioctl	=	oz8806_reg_ioctl,
	.open = oz8806_reg_open,
	.release = oz8806_reg_close,
};

static struct miscdevice misc = {
	.minor = MISC_DYNAMIC_MINOR,
	.name = DEVICE_NAME,
	.fops = &dev_fops,
};

static int __init dev_init(void)
{
	int ret;
	ret = misc_register(&misc);
	return ret;
}

static void __exit dev_exit(void)
{
	misc_deregister(&misc);
}




#if 0
static int OZ8806_detect(struct i2c_client *client, int kind,
			  struct i2c_board_info *info)
{
	struct i2c_adapter *adapter = client->adapter;

	if (!i2c_check_functionality(adapter, I2C_FUNC_SMBUS_WRITE_BYTE_DATA
				     | I2C_FUNC_SMBUS_READ_BYTE))
		return -ENODEV;

	strlcpy(info->type, MYDRIVER, I2C_NAME_SIZE);

	return 0;
}
#endif

static void batt_lower_voltage_alarm(void)
{
	static int critical_alarm_level;
	int type;

	mutex_lock(&batt_id_lock);
	type = battery_type;
	mutex_unlock(&batt_id_lock);

	if (type == 0)
	{
		batt_dbg("%s: invalide battery type", __func__);
		return;
	}

	if (batt_info->fVolt < critical_alarm_vol_ptr[type - 1]) {

		critical_alarm_level++;

		batt_dbg("voltage critical low (%d < %d mV) triggered %d times",
			batt_info->fVolt, critical_alarm_vol_ptr[type - 1], critical_alarm_level);

		if (critical_alarm_level > 3)
		{
			if (the_OZ8806->charging_source == CHARGER_BATTERY)
				critical_low_batt_shutdown = 1;
			else if (the_OZ8806->overload)
				critical_low_batt_shutdown = 1;
		}
	}
	else
	{
		critical_alarm_level = 0;
		critical_low_batt_shutdown = 0;
	}

	if (critical_low_batt_shutdown)
	{
		batt_dbg("voltage critical low triggered shutdown");
		wake_lock(&batt_shutdown_wake_lock);
		schedule_delayed_work(&shutdown_work,
				    msecs_to_jiffies(500));
	}
}

static void modify_timer_by_charger_status(unsigned int *interval)
{
	u8 battery_state;

	*interval = INTERVAL_NORMAL;
	
	if (battery_info_last.charging_source != the_OZ8806->charging_source)
	{
		if (battery_info_last.charging_source == CHARGER_BATTERY 
			&& batt_info->fCurr * 1000 < 0)
			*interval = INTERVAL_ERROR;
		else if (battery_info_last.charging_source != CHARGER_BATTERY 
			&& batt_info->fCurr * 1000 > 0)
			*interval = INTERVAL_ERROR;
	}

	if (overheat)
	{
		batt_dbg("charger temp error.");
		*interval = INTERVAL_ERROR;
		the_OZ8806->overheat = 1;
	}
	else
		the_OZ8806->overheat = 0;

	if (the_OZ8806->charging_source == CHARGER_BATTERY)
	{
		the_OZ8806->ovp = 0;
		return;
	}

	battery_state = sprdbat_charger_status();

	

	if(battery_state == 0x00) {
		batt_dbg("charger inited, start to charge.");
	}
	else if(battery_state == 0x01) {
		
#if 0
		if (the_OZ8806->charging_source == CHARGER_AC)
			*interval = INTERVAL_AC;
#endif
	}
	else if(battery_state == 0x02) {
		batt_dbg("battery is full.");

		*interval = INTERVAL_FULL;
	}
	else if(battery_state == 0x03) {
		batt_dbg("charger error.");
		*interval = INTERVAL_ERROR;
	}

	if(battery_state == 0x03) {
		if (charger_info->vbus_ovp)
			the_OZ8806->ovp = 1;
		else
			the_OZ8806->ovp = 0;
	}
	else
		the_OZ8806->ovp = 0;
}

static void charger_event_notifier_func(int event)
{
	switch (event) {

		case CONNECT_TYPE_NONE:
			the_OZ8806->charging_source = CHARGER_BATTERY;
			overheat_stop_charge = 0;
			break;
		case CONNECT_TYPE_USB:
			the_OZ8806->charging_source = CHARGER_USB;
			break;
		case CONNECT_TYPE_AC:
			the_OZ8806->charging_source = CHARGER_AC;
			break;
		default:
			pr_crit("invalid event:%d\n", event);
			break;
	}

	if (oz88106_suspend == 0)
	{
		cancel_delayed_work_sync(&the_OZ8806->work);
		schedule_delayed_work(&the_OZ8806->work, 0);

		if (CHARGER_BATTERY == the_OZ8806->charging_source)
			cancel_delayed_work_sync(&battery_detect_work);
		else
			schedule_delayed_work(&battery_detect_work, msecs_to_jiffies(500));
	}

	batt_dbg("%s: charging source: %d",__func__, the_OZ8806->charging_source);
}

#define CHG_ONE_PERCENT_LIMIT_PERIOD_MS	(1000 * 60)
static void batt_check_overload(unsigned long time_since_last_update_ms)
{
	static unsigned int overload_count;
	static unsigned long time_accumulation;

	batt_dbg("check overload by charging_enable: %d CS=%d I=%d count=%d overload=%d",
			  the_OZ8806->charging_enabled,
			  the_OZ8806->charging_source,
			  batt_info->fCurr, overload_count,the_OZ8806->overload);
	if (the_OZ8806->charging_enabled
		&& (the_OZ8806->charging_source > 0)
		&& (batt_info->fCurr < 0 ))
	{
		time_accumulation += time_since_last_update_ms;
		if (time_accumulation >= CHG_ONE_PERCENT_LIMIT_PERIOD_MS)
		{
			if (overload_count++ < 3)
			{
				the_OZ8806->overload = 0;
			}
			else
				the_OZ8806->overload = 1;

			time_accumulation = 0;
		}
	}
	else
	{ 
		overload_count = 0;
		time_accumulation = 0;
		the_OZ8806->overload = 0;
	}
}





int32_t afe_read_cell_temp_ext(int32_t *data)
{
	int32_t ret;
	uint8_t i;
	int32_t temp;
	int32_t buf;


	for(i = num_0; i < 3; i++){
		ret = oz8806_temp_read(&buf);
		if(ret >= 0)	break;
		msleep(5);
	}
	if(i >= 3){
		printk("temp ret is %d\n",ret);
		return ret;
	} 

	if(the_OZ8806->charging_source == CHARGER_BATTERY) 
		buf = buf - batt_info->fCurr * 75 /1000;
	else 
		buf = buf - batt_info->fCurr * 65 /1000;
	
	if((buf >= config_data.temp_ref_voltage)|| (buf <= num_0)){
		*data = num_25;
	}
	else{
		temp = buf * config_data.temp_pull_up;
		temp = temp / (config_data.temp_ref_voltage - buf);
		*data =	one_latitude_table(TEMPERATURE_DATA_NUM,cell_temp_data,temp);
		 
	}

	
	return ret;
}


static int oz8806_battery_get_property(struct power_supply *psy,
					enum power_supply_property psp,
					union power_supply_propval *val)
{
	int ret = 0;
	
	struct OZ8806_data *data = container_of(psy, struct OZ8806_data, bat);
	switch (psp) {
	
	case POWER_SUPPLY_PROP_STATUS:
		#if 0
		if(gpio_get_value(data->dc_det_pin))
			val->intval = 3; 
		else
			val->intval = 1;	
		#endif

		if (data->charging_source == CHARGER_BATTERY)
			val->intval = POWER_SUPPLY_STATUS_DISCHARGING; 
		else if(data->charging_source == CHARGER_USB ||
		        data->charging_source == CHARGER_AC )
		{
			if (batt_info->fRSOC == 100)
				val->intval = POWER_SUPPLY_STATUS_FULL;
			else
				val->intval = POWER_SUPPLY_STATUS_CHARGING;	

		}
		else
			val->intval = POWER_SUPPLY_STATUS_DISCHARGING;

		if (!the_OZ8806->charging_enabled)
			val->intval = POWER_SUPPLY_STATUS_DISCHARGING;
		break;

	case POWER_SUPPLY_PROP_VOLTAGE_NOW:
		val->intval = batt_info->fVolt * 1000;
		break;
	case POWER_SUPPLY_PROP_PRESENT:
		val->intval = 1;
		break;
	case POWER_SUPPLY_PROP_CURRENT_NOW:
		val->intval = batt_info->fCurr * 1000;
		break;
	case POWER_SUPPLY_PROP_CAPACITY:
#ifdef BATTERY_DEBUG
		if(battery_level_hold == true){
			val->intval = 70;
		}else{
			val->intval = batt_info->fRSOC;
		}
#else
		val->intval = batt_info->fRSOC;
#endif
		break;
	case POWER_SUPPLY_PROP_TECHNOLOGY:
		val->intval = POWER_SUPPLY_TECHNOLOGY_LION;	
		break;

	case POWER_SUPPLY_PROP_HEALTH:

		val->intval = POWER_SUPPLY_HEALTH_GOOD;

		mutex_lock(&data->batt_info_lock);
		if (data->ovp)
			val->intval = POWER_SUPPLY_HEALTH_OVERVOLTAGE;
		else if (data->overheat)
			val->intval = POWER_SUPPLY_HEALTH_OVERHEAT;
		mutex_unlock(&data->batt_info_lock);
		break;

	case POWER_SUPPLY_PROP_TEMP:
		
		val->intval = battery_info_last.batt_temp * 10;
		break;

	case POWER_SUPPLY_PROP_CHARGE_FULL_DESIGN:
		val->intval = gas_gauge->fcc_data;
		break;

	case POWER_SUPPLY_PROP_CHARGE_NOW:
		val->intval = batt_info->sCaMAH;
		break;

	case POWER_SUPPLY_PROP_ENERGY_FULL_DESIGN:
		val->intval = gas_gauge->fcc_data;;
		break;

	case POWER_SUPPLY_PROP_ENERGY_NOW:
		val->intval = batt_info->sCaMAH;
		break;

	default:
		return -EINVAL;
	}

	return ret;
}

#if 0
static int oz8806_ac_get_property(struct power_supply *psy,
			enum power_supply_property psp,
			union power_supply_propval *val)
{
	int ret = 0;
	struct OZ8806_data *data = container_of(psy, struct OZ8806_data, ac);
	
	switch (psp) {
		case POWER_SUPPLY_PROP_ONLINE:
			if (psy->type == POWER_SUPPLY_TYPE_MAINS){
#if 0
				if(gpio_get_value(data->dc_det_pin))
					val->intval = 0;	
				else
					val->intval = 1;	
#endif
				val->intval = 0;	
			}
			break;
		
	default:
		ret = -EINVAL;
		break;
	}
	return ret;
}
#endif
static void oz8806_powersupply_init(struct OZ8806_data *data)
{
	data->bat.name = "battery";
	data->bat.type = POWER_SUPPLY_TYPE_BATTERY;
	data->bat.properties = oz8806_battery_props;
	data->bat.num_properties = ARRAY_SIZE(oz8806_battery_props);
	data->bat.get_property = oz8806_battery_get_property;
#if 0	
	data->ac.name = "ac";
	data->ac.type = POWER_SUPPLY_TYPE_MAINS;
	data->ac.properties = oz8806_ac_props;
	data->ac.num_properties = ARRAY_SIZE(oz8806_ac_props);
	data->ac.get_property = oz8806_ac_get_property;
#endif	
}

static void shutdown_worker(struct work_struct *work)
{
	batt_dbg("%s:shutdown device", __func__);
	kernel_power_off();
	wake_unlock(&batt_shutdown_wake_lock);
}

static void oz8806_battery_detect_worker(struct work_struct *work)
{
	int adc_value = 0;
	int vol = 0;
	unsigned int interval = BATT_DETECT_INTERBAL_MS;

	adc_value = sci_adc_get_value(ADC_CHANNEL_1, true);
	batt_dbg("ADC_CHANNEL_1=%d", adc_value);
	vol = sprdchg_adc_to_vol(ADC_CHANNEL_1, 1, adc_value);
	batt_dbg("sprdchg_adc_to_vol=%d\n", vol);
	if (vol > BATT_SUNWADA_ID_MIN && vol < BATT_SUNWADA_ID_MAX)
	{
		batt_dbg("Sunwanda battery is present");
		mutex_lock(&batt_id_lock);
		battery_type = 1;
		mutex_unlock(&batt_id_lock);

		invalid_battery_id_count = 0;
	}
	else if (vol > BATT_TIANYU_ID_MIN && vol < BATT_TIANYU_ID_MAX)
	{
		batt_dbg("Tianyu battery is present");
		mutex_lock(&batt_id_lock);
		battery_type = 2;
		mutex_unlock(&batt_id_lock);

		invalid_battery_id_count = 0;
	}
	else
	{
		mutex_lock(&batt_id_lock);
		battery_type = 0;
		mutex_unlock(&batt_id_lock);

		invalid_battery_id_count++;
		batt_dbg("no valid battery is present, count:%d\n", invalid_battery_id_count);

		interval = BATT_FILER_DELAY;

#ifdef BATTERY_SHUTDOWN
		if (invalid_battery_id_count > 3 && shutdown == false)
		{
			shutdown = true;
			wake_lock(&batt_shutdown_wake_lock);
#ifdef BATTERY_DEBUG
			batt_dbg("schedule shutdown_work to 10s");
			schedule_delayed_work(&shutdown_work,
					msecs_to_jiffies(10*1000));
#else
			batt_dbg("schedule shutdown_work to 50ms");
			schedule_delayed_work(&shutdown_work,
					msecs_to_jiffies(BATT_REMOVED_SHUTDOWN_DELAY_MS));
#endif
			
		}
#endif
	}
	batt_dbg("schedule battery_detect_work");
	schedule_delayed_work(&battery_detect_work,
			               msecs_to_jiffies(interval));
}

static int should_send_batt_uevent(void)
{
	int send = 0;
	struct battery_info_reply battery_info;
	static int temp_over_68c_count = 0;

	battery_info.batt_vol = batt_info->fVolt * 1000;
	battery_info.batt_temp = batt_info->fCellTemp;
	battery_info.batt_current = batt_info->fCurr * 1000;
	battery_info.level = batt_info->fRSOC;
	battery_info.full_bat = gas_gauge->fcc_data;
	battery_info.charging_source = the_OZ8806->charging_source;
	battery_info.over_vchg = the_OZ8806->ovp;
	battery_info.temp_fault = the_OZ8806->overheat;
	battery_info.batt_id = battery_type;
	battery_info.overload = the_OZ8806->overload;

	if (battery_info.charging_source != battery_info_last.charging_source) 
		send = 1; 
	else if (battery_info.temp_fault != battery_info_last.temp_fault) 
		send = 2; 
	else if (battery_info.over_vchg != battery_info_last.over_vchg) 
		send = 3; 
	else if (battery_info.overload != battery_info_last.overload)
		send = 10;
	else if (battery_info.level != battery_info_last.level) 
		send = 4; 
	else if (battery_info.batt_temp != battery_info_last.batt_temp) 
		send = 6; 
	else if (battery_info.batt_id != battery_info_last.batt_id) 
		send = 7; 


	else if (battery_info.batt_vol != battery_info_last.batt_vol)
		send = 5;
	else if (battery_info.batt_current != battery_info_last.batt_current) 
		send = 8;
	

	battery_info_last.batt_vol =		battery_info.batt_vol;
	battery_info_last.batt_temp =		battery_info.batt_temp;
	battery_info_last.batt_current =	battery_info.batt_current;
	battery_info_last.level =			battery_info.level;
	battery_info_last.full_bat =		battery_info.full_bat;
	battery_info_last.charging_source =	battery_info.charging_source;
	battery_info_last.over_vchg =		battery_info.over_vchg;
	battery_info_last.temp_fault =		battery_info.temp_fault;
	battery_info_last.batt_id =			battery_info.batt_id;
	battery_info_last.overload =		battery_info.overload;

	if (battery_info_last.batt_temp > BAT_TEMP_SHUTDOWN) {
		temp_over_68c_count++;
		if (temp_over_68c_count < 3) {

			batt_dbg("temp_over_68c_count=%d, (temp=%d)",
					temp_over_68c_count, battery_info_last.batt_temp);

			battery_info_last.batt_temp = BAT_TEMP_SHUTDOWN;
		}
	} 
	else {
		
		temp_over_68c_count = 0;
	}

	
	return send;
}



#ifdef 	TEMPERATURE_CHECK
static void temperature_safety_check(void)
{
	
	static uint8_t vbus_lower = 0;
	
	if(batt_info->fCellTemp <= 0)
	{
		o2_stop_charge();
		
		if(wake_lock_active(&battery_wake_lock))
		{
			wake_unlock(&battery_wake_lock);
		}
		batt_dbg("temp low,stop charge %d", batt_info->fCellTemp);
		temp_error_flag = 1;
				

	}
	else if((batt_info->fCellTemp > 0 )&&(batt_info->fCellTemp <= 10))
	{
		if(charger_info->charger_current > 600)
		{
			seaelf_set_charger_current(600);
		}
		if(charger_info->vbus_current > 500)
		{
			seaelf_set_vbus_current(500);
			vbus_lower = 1;
		}

		if(charger_info->chg_volt > 4350)
		{
			seaelf_set_chg_volt(4350);
		}
			
		if(!wake_lock_active(&battery_wake_lock))
		{
			wake_lock(&battery_wake_lock);
		}
		batt_dbg("temp low,lower charge current %d", batt_info->fCellTemp);
		temp_error_flag = 1;
				
	}
	else if((batt_info->fCellTemp > 10 )&&(batt_info->fCellTemp <= 50))
	{
		if(charger_info->charger_current <= 600)
		{
			seaelf_set_charger_current(1200);
		}

		if(vbus_lower)
		{
			vbus_lower = 0;
			seaelf_set_vbus_current(900);
		}
		
		if(wake_lock_active(&battery_wake_lock))
		{
			wake_unlock(&battery_wake_lock);
		}
		temp_error_flag =0;
				

	}
	else if(batt_info->fCellTemp > 50)
	{
		o2_stop_charge();
		
		if(wake_lock_active(&battery_wake_lock))
		{
			wake_unlock(&battery_wake_lock);
		}
		batt_dbg("temp high,stop charge %d", batt_info->fCellTemp);
		temp_error_flag =1;
				
	}


}
static void temperature_safety_setting(void)
{
	static uint8_t vbus_lower = 0;
	
	batt_dbg("%s", __func__);
	if((batt_info->fCellTemp <= BAT_COOL))
	{
		if(charger_info->charger_current > 600)
		{
			seaelf_set_charger_current(600);
		}

		if (oz8806_in_suspend) 
			seaelf_set_vbus_current(500);
		else 
		{
			
			
			if (the_OZ8806->charging_source == CHARGER_AC)
				seaelf_set_vbus_current(900);
			else if (the_OZ8806->charging_source == CHARGER_USB)
				seaelf_set_vbus_current(500);
		}


		if(charger_info->chg_volt > 4350)
		{
			seaelf_set_chg_volt(4350);
		}
			
		if(!wake_lock_active(&battery_wake_lock))
		{
			wake_lock(&battery_wake_lock);
		}
		batt_dbg("temp low,lower charge current %d", batt_info->fCellTemp);
		temp_error_flag = 1;
				
	}
	else
	{
		if(charger_info->charger_current <= 600)
		{
			seaelf_set_charger_current(1200);
		}

		if (the_OZ8806->charging_source == CHARGER_AC)
			seaelf_set_vbus_current(900);
		else if (the_OZ8806->charging_source == CHARGER_USB)
			seaelf_set_vbus_current(500);

		if(wake_lock_active(&battery_wake_lock))
		{
			wake_unlock(&battery_wake_lock);
		}
		temp_error_flag =0;
	}
}

#endif

int boot_mode = 0;
static int is_off_mode_charging(char *str)
{
	if (strcmp(str, "normal") == 0)
		boot_mode = 0;
	else if (strcmp(str, "charger") == 0)
		boot_mode = 1;
	return 0;
}
__setup("androidboot.mode=", is_off_mode_charging);

static void oz8806_battery_work(struct work_struct *work)
{
	struct OZ8806_data *data = container_of(work, struct OZ8806_data, work.work); 
	unsigned long time_since_last_update_ms;
	static unsigned long cur_jiffies;
	
	int32_t temp_old  = 0;
	static int last_ilimit;
	

	time_since_last_update_ms = (jiffies - cur_jiffies) * MSEC_PER_SEC / HZ;
	cur_jiffies = jiffies;
	
	

	if(bmu_init_ok)
	{
		temp_old = batt_info->fCellTemp;
		
	}
		
		
		
	mutex_lock(&data->update_lock);
	bmu_polling_loop();
	mutex_unlock(&data->update_lock);
	
	

	

	
	

	printk("********************************************************\n");	
	if (battery_info_last.charging_source != the_OZ8806->charging_source && bmu_init_ok)
	{
		if ((battery_info_last.charging_source == CHARGER_BATTERY && batt_info->fCurr * 1000 < 0) ||
			(battery_info_last.charging_source != CHARGER_BATTERY && batt_info->fCurr * 1000 > 0))
		{
			batt_info->fCellTemp = temp_old;
			batt_dbg("batt_info->fCellTemp = temp_old");	 
		}
		else 
			afe_read_cell_temp_ext(&batt_info->fCellTemp);
	}
	
	else 
		afe_read_cell_temp_ext(&batt_info->fCellTemp); 															
	batt_dbg("old temp: %d, compensation temp is %d",temp_old, batt_info->fCellTemp);
	
	printk("********************************************************\n");
	


	
	
	
	
	
	if(!overheat_stop_charge)
	{
		if((batt_info->fCellTemp >= BAT_HOT) || (batt_info->fCellTemp <= BAT_COLD))
			abnormal_temp_times++;
		else
			abnormal_temp_times = 0;
		batt_dbg("abnormal_temp_times:%d\n", abnormal_temp_times);
		if(abnormal_temp_times > 2)
		{
			batt_dbg("abnormal_temp, stop charge");
			

			if (the_OZ8806->charging_source != CHARGER_BATTERY) 
			{
				overheat_stop_charge = 1;
#ifdef BATTERY_DEBUG
				if (stop_charge)
					o2_stop_charge();
#else
				o2_stop_charge();
#endif
			}

			overheat = 1;
		}
		else 
			overheat = 0;
	}
	else
	{
		if((batt_info->fCellTemp <= BAT_HOT_RECOVERY) && (batt_info->fCellTemp >= BAT_COLD_RECOVERY))
		{
			batt_dbg("temp fall, start charge");
			abnormal_temp_times = 0;
			overheat_stop_charge = 0;
			overheat = 0;
			if (the_OZ8806->charging_source != CHARGER_BATTERY) 
			{
				o2_charger_start_type(the_OZ8806->charging_source);
			}
		}

		if (the_OZ8806->charging_source == CHARGER_AC)
			seaelf_set_vbus_current(900);
		else if (the_OZ8806->charging_source == CHARGER_USB)
			seaelf_set_vbus_current(500);
	}

	
	
	if((!gas_gauge->vbus_ok) && (!overheat_stop_charge))  
	{
		if((batt_info->fVolt >= (config_data.charge_cv_voltage -100))&&(batt_info->fCurr >= DISCH_CURRENT_TH) &&
			(batt_info->fCurr <  config_data.charge_end_current)&& (!charge_ok_status))
		{
			charge_times++;
			
			if(charge_times >= 2)
			{
				charger_finish	 = 1;
				charge_ok_status = 1;
				charge_times = 0;
				batt_dbg("enter exteral charger finish");
			}
		}
		if((batt_info->fCurr < DISCH_CURRENT_TH) || (batt_info->fCurr > config_data.charge_end_current))
		{
			charge_times = 0;
			charge_ok_status = 0;
			charger_finish	 = 0;
		}
	}

	if((batt_info->fRSOC <= 0) && (batt_info->fCurr > 10))
		batt_info->fRSOC = 1;

	

	
	
	mutex_lock(&data->batt_info_lock);
	if (bmu_init_ok)
		modify_timer_by_charger_status(&data->interval);
	mutex_unlock(&data->batt_info_lock);
	

	
	
	
		
	if(the_OZ8806->charging_source == CHARGER_AC)
	{
		if (bmu_init_ok)
			oz_ilmt_work();	
		gas_gauge->charge_max_ratio = 3000;
	}
	else
	{
		
		bILMT_ok = 0;		
		bILMT_inc = 0;		
		fCurrMax = 0;		
		
	}
	if(the_OZ8806->charging_source == CHARGER_USB)
		gas_gauge->charge_max_ratio = 1200;

	#ifdef TEMPERATURE_CHECK
		if(bmu_init_ok && (!overheat_stop_charge) && the_OZ8806->charging_source != CHARGER_BATTERY)
			
			temperature_safety_setting();
		else temp_error_flag = 0;
		
		if(the_OZ8806->charging_source == CHARGER_BATTERY)
		{
			if(wake_lock_active(&battery_wake_lock))
			{
				wake_unlock(&battery_wake_lock);
			}
		}
	#endif

	if (the_OZ8806->ovp || the_OZ8806->overheat)
		the_OZ8806->charging_enabled = 0;
	else
		the_OZ8806->charging_enabled = 1;

	
	batt_check_overload(time_since_last_update_ms);
	
	batt_lower_voltage_alarm();

	if (should_send_batt_uevent() != 0)
	{
		power_supply_changed(&data->bat);
	}

	
	if (boot_mode == 0 && oz8806_in_suspend == 0 && the_OZ8806->charging_source == CHARGER_AC)
	{
		if (batt_info->fRSOC > 30 && batt_info->fCellTemp >= 39 && !the_OZ8806->overload)
		{
			printk("********************************************************\n");	
			if (last_ilimit >= 900) {
				seaelf_set_vbus_current(500);	
				batt_dbg("to reduce device temperature, set ILMT: %d", 500);
			}
			else
			{
				seaelf_set_vbus_current(900);
				batt_dbg("to reduce device temperature, set ILMT: %d", 900);
			}
			printk("********************************************************\n");	
		}
	}

	last_ilimit = charger_info->vbus_current;
	batt_dbg("the final ILMT: %d", last_ilimit);

	batt_dbg("since last batt update = %lu ms, interval:%d ms,"
			  "ovp:%d, overheat:%d, overload:%d",
			  time_since_last_update_ms, data->interval,
			  the_OZ8806->ovp, the_OZ8806->overheat, the_OZ8806->overload);
	batt_dbg("l=%d v=%d t=%d c=%d ch=%d",
			  batt_info->fRSOC, batt_info->fVolt, 
			  batt_info->fCellTemp, batt_info->fCurr, the_OZ8806->charging_source);
	
	schedule_delayed_work(&data->work, msecs_to_jiffies(data->interval));
}

static int oz_ilmt_work(void)
{
	int ret = 1;
	if ((!charger_info) || (!batt_info))
		return ret;
	if (batt_info->fCurr > 0) {				
		if (charger_info->vbus_current >= 900)	
		{
			bILMT_ok = 1;	
			bILMT_inc = 1;	
			batt_dbg("se bILMT_ok:%d", bILMT_ok);
			ret = 0;
		}
		else {								
			if (!bILMT_inc) {	
				bILMT_inc = 1;	
				ret = seaelf_set_vbus_current(900);	
				batt_dbg("test ILMT updatewhen current >0 %d", 900);
			}
			else{
				ret = 0;		
				batt_dbg("fix when current > 0");
			}
		}
	}
	else {	
		if (!(bILMT_ok) && (batt_info->fCurr < fCurrMax)) {
			if (charger_info->vbus_current >= 900) {
				ret = seaelf_set_vbus_current(500);	
				batt_dbg("test ILMT update %d", 500);
			}
			else {
				ret = seaelf_set_vbus_current(900);	
				batt_dbg("test ILMT update %d", 900);
			}
		}
		else{
			ret = 0;
			batt_dbg("test return current < 0");
		}
	}
	
	if (batt_info->fCurr > fCurrMax)
		fCurrMax = batt_info->fCurr;			
	batt_dbg("fCurrMax: %d, bILMT_ok: %d,bILMT_inc: %d \n",fCurrMax,bILMT_ok,bILMT_inc);
	batt_info->fPrevCurr = batt_info->fCurr;	
	return ret;
}
#if defined(BATTERY_DEBUG)
ssize_t store_level_hold(struct kobject *kobj, struct kobj_attribute *attr, const char *buf, size_t count)
{
	int val = 0;
	if(count)
		val = buf[0] == '0'? 0:1;
	batt_dbg("store level hold %d",val);
	if(val == 1)
		battery_level_hold = true;
	else
		battery_level_hold = false;
	return count;
}
static struct kobj_attribute level_hold_attr = {
	.attr   = {
		.name = __stringify(level_hold),
		.mode = 0664,
	},
	.show = NULL,
	.store   = store_level_hold,
};
ssize_t stop_charge_show(struct kobject *kobj, struct kobj_attribute *attr, char *buf)
{
	return sprintf(buf, "%d\n", stop_charge);
}
ssize_t stop_charge_store(struct kobject *kobj, struct kobj_attribute *attr, const char *buf, size_t count)
{
	if (count)
		stop_charge = buf[0] == '0'? 0:1;
	return count;
}
static struct kobj_attribute stop_charge_attr = {
	.attr   = {
		.name = __stringify(stop_charge),
		.mode = 0664,
	},
	.show = stop_charge_show,
	.store = stop_charge_store,
};
ssize_t over_vchg_store(struct kobject *kobj, struct kobj_attribute *attr, const char *buf, size_t count)
{
	mutex_lock(&the_OZ8806->batt_info_lock);
	if (count)
		the_OZ8806->ovp = (buf[0] == '0'? 0: 1);
	mutex_unlock(&the_OZ8806->batt_info_lock);
	return count;
}
ssize_t batt_id_store(struct kobject *kobj, struct kobj_attribute *attr, const char *buf, size_t count)
{
	mutex_lock(&batt_id_lock);
	if (count)
	{
		if (buf[0] == '1')
			battery_type = 1;
		else if (buf[0] == '2')
			battery_type = 2;
		else if (buf[0] == '0')
			battery_type = 0;
		else
			battery_type = 0;
	}
	batt_dbg("battery_type: %d", battery_type);
	mutex_unlock(&batt_id_lock);
	return count;
}
#endif
ssize_t over_vchg_show(struct kobject *kobj, struct kobj_attribute *attr, char *buf)
{
	int ret = 0;

	mutex_lock(&the_OZ8806->batt_info_lock);
	if (the_OZ8806->ovp)
		ret = 1;
	mutex_unlock(&the_OZ8806->batt_info_lock);

	return sprintf(buf, "%d\n", ret);
}
static struct kobj_attribute over_vchg_attr = {
	.attr   = {
		.name = __stringify(over_vchg),
#if defined(BATTERY_DEBUG)
		.mode = 0664,
#else
		.mode = S_IRUGO,
#endif
	},
	.show = over_vchg_show,
#if defined(BATTERY_DEBUG)
	.store = over_vchg_store,
#endif
};
ssize_t batt_id_show(struct kobject *kobj, struct kobj_attribute *attr, char *buf)
{
	int ret = 0;

	mutex_lock(&batt_id_lock);
	ret = battery_type;
	mutex_unlock(&batt_id_lock);

	return sprintf(buf, "%d\n", ret);
}
static struct kobj_attribute batt_id_attr = {
	.attr   = {
		.name = __stringify(batt_id),
#if defined(BATTERY_DEBUG)
		.mode = 0664,
#else
		.mode = S_IRUGO,
#endif
	},
	.show = batt_id_show,
#if defined(BATTERY_DEBUG)
	.store = batt_id_store,
#endif
};
ssize_t overload_show(struct kobject *kobj, struct kobj_attribute *attr, char *buf)
{
	int ret = 0;
	mutex_lock(&the_OZ8806->batt_info_lock);
	ret = the_OZ8806->overload;
	mutex_unlock(&the_OZ8806->batt_info_lock);

	return sprintf(buf, "%d\n", ret);
}
static struct kobj_attribute overload_attr = {
	.attr   = {
		.name = __stringify(overload),
		.mode = S_IRUGO,
	},
	.show = overload_show,
};

static struct attribute * g[] = {
#if defined(BATTERY_DEBUG)
	&level_hold_attr.attr,
	&stop_charge_attr.attr,
#endif
	&over_vchg_attr.attr,
	&batt_id_attr.attr,
	&overload_attr.attr,
	NULL,
};
static struct attribute_group attr_group = {
	.attrs = g,
};

static int creat_battery_attr(struct power_supply *psy)
{
	int ret = 0;
	struct device *dev = psy->dev;
	struct kobject kobj;
	if(NULL == dev){
		printk(KERN_ERR "[BATT]: failed to register battery\n");
		return EINVAL;
	}
	kobj = dev->kobj;
	ret = sysfs_create_group(&kobj, &attr_group);
	return ret;
}

static int oz8806_suspend_notifier(struct notifier_block *nb,
				unsigned long event,
				void *dummy)
{
	struct OZ8806_data *data = container_of(nb, struct OZ8806_data, pm_nb);
	
	
	
	switch (event) {
	case PM_SUSPEND_PREPARE:
		batt_dbg("OZ8806 notified suspend");
		cancel_delayed_work_sync(&data->work);

		oz88106_suspend = 1;

		if (the_OZ8806->charging_source != CHARGER_BATTERY) 
			cancel_delayed_work_sync(&battery_detect_work);

		
		
		if((the_OZ8806->charging_source == CHARGER_USB) ||(the_OZ8806->charging_source == CHARGER_AC))
		{
			adapter_in_pre = 1;
			if(the_OZ8806->charging_source == CHARGER_AC)
			{
				sprdchg_timer_enable1(60);
				ac_charge_time_en = 1;
			}
		}

		else
			adapter_in_pre = 0;
		
		batt_dbg("PM_SUSPEND_PREPARE adapter_in_pre : %d\n",adapter_in_pre);
		batt_dbg("the_OZ8806->charging_source : %d\n",the_OZ8806->charging_source);

		return NOTIFY_OK;
	case PM_POST_SUSPEND:
		batt_dbg("OZ8806 notified resume");

		if(ac_charge_time_en)
		{
			ac_charge_time_en = 0;
			sprdchg_timer_disable1();
		}
		
		mutex_lock(&data->update_lock);

		if(the_OZ8806->charging_source != CHARGER_AC)
			bmu_wake_up_chip();

		oz88106_suspend = 0;
		
		
		mutex_unlock(&data->update_lock);

		if (the_OZ8806->charging_source != CHARGER_BATTERY) 
			schedule_delayed_work(&battery_detect_work, 0);

		
		schedule_delayed_work(&data->work, 0);

 
		return NOTIFY_OK;
	default:
		return NOTIFY_DONE;
	}

}
#define	TIMER_LOAD  ((__iomem void *)SPRD_APTIMER1_BASE + 0x20+ 0x0000)
#define	TIMER_VALUE ((__iomem void *)SPRD_APTIMER1_BASE + 0x20 + 0x0004)
#define	TIMER_CTL   ((__iomem void *)SPRD_APTIMER1_BASE + 0x20 + 0x0008)
#define	TIMER_INT   ((__iomem void *)SPRD_APTIMER1_BASE + 0x20  + 0x000C)

#define	ONETIME_MODE	(0 << 6)
#define	PERIOD_MODE	(1 << 6)

#define	TIMER_DISABLE	(0 << 7)
#define	TIMER_ENABLE	(1 << 7)

#define	TIMER_INT_EN	(1 << 0)
#define	TIMER_INT_STS	(1 << 2)
#define	TIMER_INT_CLR	(1 << 3)
#define	TIMER_INT_BUSY	(1 << 4)

static void sprdchg_timer_enable1(uint32_t cycles)
{
	__raw_writel(TIMER_DISABLE | PERIOD_MODE, TIMER_CTL);
	__raw_writel(32768 * cycles, TIMER_LOAD);
	__raw_writel(TIMER_ENABLE | PERIOD_MODE, TIMER_CTL);
	__raw_writel(TIMER_INT_EN, TIMER_INT);
}

static void sprdchg_timer_disable1(void)
{
	__raw_writel(TIMER_DISABLE | PERIOD_MODE, TIMER_CTL);
}

static int (*sprdchg_tm_cb) (void *data) = NULL;
static irqreturn_t _sprdchg_timer_interrupt1(int irq, void *dev_id)
{
	unsigned int value;

	printk("_sprdchg_timer_interrupt\n");

	value = __raw_readl(TIMER_INT);
	value |= TIMER_INT_CLR;
	__raw_writel(value, TIMER_INT);
	if (sprdchg_tm_cb) {
		sprdchg_tm_cb(dev_id);
	}
	return IRQ_HANDLED;
}

static int sprdchg_timer_init1(int (*fn_cb) (void *data), void *data)
{
	int ret = -ENODEV;
	sci_glb_set(REG_AON_APB_APB_EB1, BIT_AP_TMR1_EB);
	sprdchg_timer_disable1();
	sprdchg_tm_cb = fn_cb;

	ret =
	    request_irq(IRQ_APTMR3_INT, _sprdchg_timer_interrupt1,
			IRQF_NO_SUSPEND | IRQF_TIMER, "battery_timer", data);

	if (ret) {
		printk(KERN_ERR "request battery timer irq %d failed\n",
		       IRQ_AONTMR0_INT);
	}

	return 0;
}

static int sprdbat_timer_handler(void *data)
{
	batt_dbg("sprdbat_timer_handler\n");
	return 0;
}


struct sprdbat_auxadc_cal adc_cali = {
	4200, 3310,
	3600, 2832,
	SPRDBAT_AUXADC_CAL_NO,
};

static int __init adc_cali_start(char *str)
{
	unsigned int adc_data[2] = { 0 };
	char *cali_data = &str[1];
	if (str) {
		printk("adc_cal%s!\n", str);
		sscanf(cali_data, "%d,%d", &adc_data[0], &adc_data[1]);
		printk("adc_data: 0x%x 0x%x!\n", adc_data[0], adc_data[1]);
		adc_cali.p0_vol = adc_data[0] & 0xffff;
		adc_cali.p0_adc = (adc_data[0] >> 16) & 0xffff;
		adc_cali.p1_vol = adc_data[1] & 0xffff;
		adc_cali.p1_adc = (adc_data[1] >> 16) & 0xffff;
		adc_cali.cal_type = SPRDBAT_AUXADC_CAL_NV;
		batt_dbg("auxadc cal from cmdline ok!!! adc_data[0]: 0x%x, adc_data[1]:0x%x\n",
		     adc_data[0], adc_data[1]);
		batt_dbg("adc_cali.p0_adc=%d, adc_cali.p0_adc=%d\n",
		     adc_cali.p0_vol, adc_cali.p0_adc);
		batt_dbg("adc_cali.p1_adc=%d, adc_cali.p1_adc=%d\n",
		     adc_cali.p1_vol, adc_cali.p1_adc);
	}
	return 1;
}

__setup("adc_cal", adc_cali_start);

void adc_cali_init()
{
	if (adc_cali.cal_type == SPRDBAT_AUXADC_CAL_NO) {
		extern int sci_efuse_calibration_get(unsigned int *p_cal_data);
		unsigned int efuse_cal_data[2] = { 0 };
		if (sci_efuse_calibration_get(efuse_cal_data)) {
			adc_cali.p0_vol = efuse_cal_data[0] & 0xffff;
			adc_cali.p0_adc = (efuse_cal_data[0] >> 16) & 0xffff;
			adc_cali.p1_vol = efuse_cal_data[1] & 0xffff;
			adc_cali.p1_adc = (efuse_cal_data[1] >> 16) & 0xffff;
			adc_cali.cal_type = SPRDBAT_AUXADC_CAL_CHIP;
			batt_dbg("auxadc cal from efuse ok!!! efuse_cal_data[0]: 0x%x, efuse_cal_data[1]:0x%x\n",
				 efuse_cal_data[0], efuse_cal_data[1]);
			batt_dbg("adc_cali.p0_adc=%d, adc_cali.p0_adc=%d\n",
		     adc_cali.p0_vol, adc_cali.p0_adc);
			batt_dbg("adc_cali.p1_adc=%d, adc_cali.p1_adc=%d\n",
		     adc_cali.p1_vol, adc_cali.p1_adc);
		}
	}
}

static uint16_t sprdchg_bat_adc_to_vol(uint16_t adcvalue)
{
	int32_t temp;

	temp = adc_cali.p0_vol - adc_cali.p1_vol;
	temp = temp * (adcvalue - adc_cali.p0_adc);
	temp = temp / (adc_cali.p0_adc - adc_cali.p1_adc);
	temp = temp + adc_cali.p0_vol;

	return temp;
}

static uint16_t sprdchg_adc_to_vol(uint16_t channel, int scale,
				   uint16_t adcvalue)
{
	uint32_t result;
	uint32_t vbat_vol = sprdchg_bat_adc_to_vol(adcvalue);
	uint32_t m, n;
	uint32_t bat_numerators, bat_denominators;
	uint32_t numerators, denominators;

	sci_adc_get_vol_ratio(ADC_CHANNEL_VBAT, 0, &bat_numerators,
			      &bat_denominators);
	sci_adc_get_vol_ratio(channel, scale, &numerators, &denominators);

	
	n = bat_denominators * numerators;
	m = vbat_vol * bat_numerators * (denominators);
	result = (m + n / 2) / n;
	return result;
}

#ifdef CONFIG_HAS_EARLYSUSPEND
static int OZ8806_early_suspend(struct early_suspend *handler)
{

	batt_dbg("yyyy OZ8806 early suspend");
	o2_suspend_jiffies = jiffies;
	oz8806_in_suspend = 1;
	return 0;
}

static int OZ8806_late_resume(struct early_suspend *handler)
{
	batt_dbg("yyyy OZ8806 late resume\n");
	o2_resume_jiffies = jiffies;
	oz8806_in_suspend = 0;
	batt_dbg("yyyy OZ8806 resume_jiffies=%lu\n",o2_resume_jiffies);
	return 0;
}
#endif


static int OZ8806_probe(struct i2c_client *client,
			 const struct i2c_device_id *id)
{
	int ret;
	struct OZ8806_data *data;
	int adc_value,vol;

	if (!(data = kzalloc(sizeof(struct OZ8806_data), GFP_KERNEL)))
	{
		printk(KERN_ERR"%s:failed to malloc memory\n", __func__);
		ret = -ENOMEM;
		goto alloc_error;
	}
	adc_cali_init();

	
	
	
	
	

	
	i2c_set_clientdata(client, data);

	the_OZ8806 = data;
	the_OZ8806->charging_source = CHARGER_BATTERY;
	the_OZ8806->overheat = 0;
	the_OZ8806->ovp = 0;
	the_OZ8806->overload = 0;
	the_OZ8806->charging_enabled = 1;
	data->myclient = client;
	data->interval = INTERVAL_INIT;
	
	
	
	
	
	mutex_init(&data->update_lock);
	mutex_init(&data->batt_info_lock);
	mutex_init(&batt_id_lock);

	INIT_DELAYED_WORK(&data->work, oz8806_battery_work);

	INIT_DELAYED_WORK(&battery_detect_work, oz8806_battery_detect_worker);
	INIT_DELAYED_WORK(&shutdown_work, shutdown_worker);
	wake_lock_init(&batt_shutdown_wake_lock, WAKE_LOCK_SUSPEND,
			        "batt_shutdown");
#ifdef 	TEMPERATURE_CHECK
	wake_lock_init(&battery_wake_lock, WAKE_LOCK_SUSPEND,
			        "battery_temp_err");
#endif

	
	
	adc_value = sci_adc_get_value(ADC_CHANNEL_1, true);
	batt_dbg("ADC_CHANNEL_1=%d", adc_value);
	vol = sprdchg_adc_to_vol(ADC_CHANNEL_1, 1, adc_value);
	batt_dbg("sprdchg_adc_to_vol=%d\n", vol);

	if (vol > BATT_SUNWADA_ID_MIN && vol < BATT_SUNWADA_ID_MAX)
	{
		batt_dbg("Sunwanda battery is present");
		battery_type = 1;
	}
	else if (vol > BATT_TIANYU_ID_MIN && vol < BATT_TIANYU_ID_MAX)
	{
		batt_dbg("Tianyu battery is present");
		battery_type = 2;
	}
	else
		battery_type = 0;

	
	
	bmu_init_parameter(client);
	bmu_init_chip(&parameter_customer);

	batt_dbg("AAAA OZ8806 POWER MANAGEMENT DRIVER VERSION is %s",VERSION);

	oz8806_powersupply_init(data);

	ret = power_supply_register(&client->dev, &the_OZ8806->bat);
	if (ret) {
		printk(KERN_ERR "[BATT]: failed to register battery\n");
		goto alloc_failed;
	}
	register_charger_event_callback(&charger_event_notifier_func);

	ret = creat_battery_attr(&the_OZ8806->bat);
	if(ret){
		printk(KERN_ERR"[BATT]: Err failed to creat battery attributes\n");
		goto  bat_failed;
	}

	schedule_delayed_work(&data->work, msecs_to_jiffies(1000));
	
	
	
	
	data->pm_nb.notifier_call = oz8806_suspend_notifier;
	register_pm_notifier(&data->pm_nb);

#ifdef CONFIG_HAS_EARLYSUSPEND	
	
	the_OZ8806->early_suspend.level = EARLY_SUSPEND_LEVEL_BLANK_SCREEN + 1;
	the_OZ8806->early_suspend.suspend = OZ8806_early_suspend;
	the_OZ8806->early_suspend.resume = OZ8806_late_resume;
	register_early_suspend(&the_OZ8806->early_suspend);
#endif

	sprdchg_timer_init1(sprdbat_timer_handler, NULL);
	o2_resume_jiffies = jiffies;
	o2_suspend_jiffies = jiffies;

	return 0;					
bat_failed:
	power_supply_unregister(&the_OZ8806->bat);
alloc_failed:
	kfree(data);
alloc_error:
	printk(KERN_ERR "%s(): return %d\n", __func__, ret);
	the_OZ8806 = NULL;
	data = NULL;
	return ret;
}

#if 0
static int OZ8806_remove(struct i2c_client *client)
{
	struct OZ8806_data *data = i2c_get_clientdata(client);
	cancel_delayed_work_sync(&data->work);
	batt_dbg("OZ8806 %s", __func__);
	
	bmu_power_down_chip();
	
	power_supply_unregister(&data->bat);
	
	
	kfree(data);

	return 0;
}
#endif
static void OZ8806_shutdown(struct i2c_client *client)
{
	struct OZ8806_data *data = i2c_get_clientdata(client);
	cancel_delayed_work_sync(&data->work);
	batt_dbg("OZ8806 %s", __func__);
	
	bmu_power_down_chip();
	
	power_supply_unregister(&data->bat);
	
	
	kfree(data);
}





static const struct i2c_device_id OZ8806_id[] = {
	{ MYDRIVER, 0 },							
	{ }
};
MODULE_DEVICE_TABLE(i2c, OZ8806_id);

static const struct of_device_id oz8806_of_match[] = {
       { .compatible = "oz8806,oz8806", },
       { }
};
MODULE_DEVICE_TABLE(of, focaltech_of_match);
static struct i2c_driver OZ8806_driver = {
	.driver = {
		.name	= MYDRIVER,
		.of_match_table = oz8806_of_match,
	},
	.probe			= OZ8806_probe,
	.shutdown		= OZ8806_shutdown,
	
	
	.id_table		= OZ8806_id,

	
	
	
	
};


static int __init OZ8806_init(void)
{
	batt_dbg("%s", __func__);
	return i2c_add_driver(&OZ8806_driver);
}

static void __exit OZ8806_exit(void)
{
	batt_dbg("OZ8806 remove");
	i2c_del_driver(&OZ8806_driver);
}


#define	DRIVER_NAME	(OZ8806_driver.driver.name)

MODULE_DESCRIPTION("OZ8806 Battery Monitor IC Driver");
MODULE_LICENSE("GPL");

module_init(OZ8806_init);
module_exit(OZ8806_exit);

module_init(mm_init);
module_exit(mm_close);

module_init(dev_init);
module_exit(dev_exit);


