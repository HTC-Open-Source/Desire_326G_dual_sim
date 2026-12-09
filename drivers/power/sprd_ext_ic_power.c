



#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/err.h>
#include <linux/platform_device.h>
#include <linux/power_supply.h>
#include <linux/types.h>
#include <linux/pci.h>
#include <linux/interrupt.h>
#include <asm/io.h>
#include <linux/hrtimer.h>
#include <linux/spinlock.h>
#include <linux/gpio.h>
#include <linux/irq.h>
#include <linux/wakelock.h>
#include <linux/delay.h>
#include <mach/hardware.h>
#include <mach/adi.h>
#include <mach/adc.h>
#include <mach/gpio.h>
#include <linux/device.h>
#include <mach/sci.h>
#include <mach/sci_glb_regs.h>


#include <linux/slab.h>
#include <linux/jiffies.h>
#include "sprd_battery.h"
#include "fan5405.h"
#include <mach/usb.h>
#include <linux/leds.h>

#include <linux/of.h>
#include <linux/of_device.h>
#include <linux/of_gpio.h>
#include <linux/of_irq.h>
#include "seaelf_charger.h"

struct sprdbat_drivier_data *sprdbat_data;
static struct work_struct charging_type_notifier_work; 

struct sprd_ext_ic_operations *sprd_ext_ic_op;
void  (*chargr_event_callback)(int evnet) = NULL;

static int charger_event = CONNECT_TYPE_NONE;

static enum power_supply_property sprdbat_ac_props[] = {
	POWER_SUPPLY_PROP_ONLINE,
};

static enum power_supply_property sprdbat_usb_props[] = {
	POWER_SUPPLY_PROP_ONLINE,
};

static int sprdbat_stop_charge(void);
static int sprdbat_start_charge(void);

enum sprdbat_attribute {
	BATTERY_VOLTAGE = 0,
	STOP_CHARGE,
	BATTERY_NOW_CURRENT,
	BATTERY_0,
	BATTERY_1,
	HW_SWITCH_POINT,
	CHARGER_VOLTAGE,
	BATTERY_ADC,
	SAVE_CAPACITY,
	TEMP_ADC
};

static char *supply_list[] = {
	"battery",
};


void sprd_extic_otg_power(int enable)
{
	enable = 0;
}

static int sprdchg_charger_is_adapter(void)
{
	int ret = ADP_TYPE_SDP;
	int charger_status;

	charger_status = sci_adi_read(ANA_REG_GLB_CHGR_STATUS)
	    & (BIT_CDP_INT | BIT_DCP_INT | BIT_SDP_INT);

	switch (charger_status) {
	case BIT_CDP_INT:
		ret = ADP_TYPE_CDP;
		break;
	case BIT_DCP_INT:
		ret = ADP_TYPE_DCP;
		break;
	case BIT_SDP_INT:
		ret = ADP_TYPE_SDP;
		break;
	default:
		ret = ADP_TYPE_SDP;
		break;
	}
	return ret;
}
void register_charger_event_callback(void *func_ptr)
{
	chargr_event_callback = func_ptr;

	if (charger_event == CONNECT_TYPE_AC || charger_event == CONNECT_TYPE_USB )
	{
		if (sprdbat_data)
			sprdbat_start_charge();
	}
	if(chargr_event_callback)
		chargr_event_callback(charger_event);
}
EXPORT_SYMBOL(register_charger_event_callback);


static int plugin_callback(int usb_cable,void * data)
{
	printk("charger plug in interrupt happen\n");
	
	mutex_lock(&sprdbat_data->lock);
	wake_lock_timeout(&(sprdbat_data->charger_plug_out_lock),
			SPRDBAT_PLUG_WAKELOCK_TIME_SEC * HZ);

	sprdbat_data->bat_info.module_state =
		POWER_SUPPLY_STATUS_CHARGING;

	sprdbat_data->bat_info.adp_type = sprdchg_charger_is_adapter();
	printk("===%s: adp_type=%d\n", __func__, sprdbat_data->bat_info.adp_type);
	if(sprdbat_data->bat_info.adp_type == ADP_TYPE_DCP)
	{
		sprdbat_data->bat_info.ac_online = 1;
		charger_event = CONNECT_TYPE_AC;
	}
	else
	{
		sprdbat_data->bat_info.usb_online = 1;
		charger_event = CONNECT_TYPE_USB;
	}

	mutex_unlock(&sprdbat_data->lock);

	schedule_work(&charging_type_notifier_work);

	printk("plugin_callback: end...\n");
	return 0;
}

static int plugout_callback(int usb_cable,void * data)
{
	

	printk("charger plug out interrupt happen\n");

	mutex_lock(&sprdbat_data->lock);


	

	wake_lock_timeout(&(sprdbat_data->charger_plug_out_lock),
			  SPRDBAT_PLUG_WAKELOCK_TIME_SEC * HZ);
	
	sprdbat_data->bat_info.adp_type = ADP_TYPE_UNKNOW;
	sprdbat_data->bat_info.ac_online = 0;
	sprdbat_data->bat_info.usb_online = 0;
	
	sprdbat_data->bat_info.module_state =
		    POWER_SUPPLY_STATUS_DISCHARGING;

	charger_event = CONNECT_TYPE_NONE;

	mutex_unlock(&sprdbat_data->lock);

	schedule_work(&charging_type_notifier_work);

	printk("charger plug out END....\n");
	return 0;
}


static struct usb_hotplug_callback power_cb = {
	.plugin = plugin_callback,
	.plugout = plugout_callback,
	.data = NULL,
};

#ifdef CONFIG_OF
static struct sprd_battery_platform_data *sprdbat_parse_dt(struct
							   platform_device
							   *pdev)
{
	struct sprd_battery_platform_data *pdata = NULL;

	pdata = devm_kzalloc(&pdev->dev,
			     sizeof(struct sprd_battery_platform_data),
			     GFP_KERNEL);
	if (!pdata) {
		return NULL;
	}

	return pdata;
}
#else
static struct sprd_battery_platform_data *sprdbat_parse_dt(struct
							   platform_device
							   *pdev)
{
	return NULL;
}
#endif

static int sprdbat_ac_get_property (struct power_supply *psy,
			enum power_supply_property psp,
			union power_supply_propval *val)
{
	int ret = 0;
	struct sprdbat_drivier_data *data = container_of(psy,
				struct sprdbat_drivier_data,
				ac);

	switch (psp){
		case POWER_SUPPLY_PROP_ONLINE:
		
		
			val->intval = data->bat_info.ac_online ? 1 : 0;
			break;

		default:
			ret = -EINVAL;
			break;
		}
	return ret;
}

static int sprdbat_usb_get_property(struct power_supply *psy,
			enum power_supply_property psp,
			union power_supply_propval *val)
{
	int ret = 0;
	struct sprdbat_drivier_data *data = container_of(psy,
				struct sprdbat_drivier_data,
				usb);

	switch (psp){
		case POWER_SUPPLY_PROP_ONLINE:
			val->intval = data->bat_info.usb_online ? 1 : 0;
			break;
			
		default:
			ret = -EINVAL;
			break;
	}
	return ret;
}

static int sprdbat_start_charge(void)
{
	printk("fan54015 ext ic start charge\n");
	sprd_ext_ic_op->ic_init();
	if(sprdbat_data->bat_info.adp_type == ADP_TYPE_DCP){
		sprd_ext_ic_op->charge_start_ext(1);   
	}
	else{
		sprd_ext_ic_op->charge_start_ext(0);  
	}

	return 0;
}

static int sprdbat_stop_charge(void)
{
	sprd_ext_ic_op->charge_stop_ext();
	sprdbat_data->bat_info.chg_start_time = 0;
	printk("sprdbat_stop_charge\n");
	
	return 0;
}

static void send_usb_connect_notify(struct work_struct *w)
{
	printk("send charging type %d\n", charger_event);

	if(!chargr_event_callback || !sprdbat_data)
		return;

	if (charger_event == CONNECT_TYPE_AC || charger_event == CONNECT_TYPE_USB )
	{
		sprdbat_start_charge();
		if (charger_event == CONNECT_TYPE_AC)
			power_supply_changed(&sprdbat_data->ac);
		else 
			power_supply_changed(&sprdbat_data->usb);
	}

	chargr_event_callback(charger_event);
}
#if 0
static void sprdbat_charge_works(struct work_struct * work)
{

	int battery_state;
	
	printk("sprdbat_charge_works----------start\n");
	
	mutex_lock(&sprdbat_data->lock);

	battery_state = sprd_ext_ic_op->get_charging_status();
	printk("######## battery_state = %d\n",battery_state);
	if(battery_state == 0x00) {
		printk("###### charger inited, start to charge.\n");
		sprdbat_start_charge();
		sprdbat_data->bat_info.module_state = POWER_SUPPLY_STATUS_CHARGING;
	}
	else if(battery_state == 0x01) {
		printk("###### battery is charging ...\n");
		sprdbat_data->bat_info.module_state =
			POWER_SUPPLY_STATUS_CHARGING;
	}
	else if(battery_state == 0x02) {
		printk("###### battery is full.\n");
		sprdbat_stop_charge();
		sprdbat_data->bat_info.module_state =
			POWER_SUPPLY_STATUS_FULL;
	}
	else if(battery_state == 0x03) {
		printk("###### charger error.\n");
		sprdbat_stop_charge();
	}
	
	mutex_unlock(&sprdbat_data->lock);

	printk("sprdbat_charge_works----------end\n");

	schedule_delayed_work(&sprdbat_charge_work, msecs_to_jiffies(4 * 1000));
		
}
#endif
int sprdbat_charger_status(void)
{
	int battery_state;

	battery_state = sprd_ext_ic_op->get_charging_status();
	return battery_state;
}
EXPORT_SYMBOL(sprdbat_charger_status);

static int sprdbat_probe(struct platform_device *pdev)
{
	int ret = -ENODEV;
	struct sprdbat_drivier_data *data;
	struct device_node *np = pdev->dev.of_node;

	printk("sprdbat_zo101_probe start\n");


#ifdef CONFIG_OF
	if (!np) {
		dev_err(&pdev->dev, "device node not found\n");
		return -EINVAL;
	}
#endif
	
	data = kzalloc(sizeof(*data), GFP_KERNEL);
	if(data == NULL) {
		ret = -ENOMEM;
		goto err_data_alloc_failed;
	}

	if (np) {
		data->pdata = sprdbat_parse_dt(pdev);
	} else {
		data->pdata = dev_get_platdata(&pdev->dev);
	}

	data->dev = &pdev->dev;
	platform_set_drvdata( pdev, data);
	sprdbat_data = data;

	sprdbat_data->bat_info.adp_type = ADP_TYPE_UNKNOW;
	sprdbat_data->bat_info.ac_online = 0;
	sprdbat_data->bat_info.usb_online = 0;
	
	
	sprd_ext_ic_op = sprd_get_ext_ic_ops();

	data->start_charge = sprdbat_start_charge;
	data->stop_charge = sprdbat_stop_charge;


	data->ac.properties = sprdbat_ac_props;
	data->ac.num_properties = ARRAY_SIZE(sprdbat_ac_props);
	data->ac.get_property = sprdbat_ac_get_property;
	data->ac.name = "ac";
	data->ac.type = POWER_SUPPLY_TYPE_MAINS;
	data->ac.supplied_to = supply_list;
	data->ac.num_supplicants = ARRAY_SIZE(supply_list);
	ret = power_supply_register(&pdev->dev, &data->ac);
	if (ret)
		goto err_ac_failed;

	data->usb.properties = sprdbat_usb_props;
	data->usb.num_properties = ARRAY_SIZE(sprdbat_usb_props);
	data->usb.get_property = sprdbat_usb_get_property;
	data->usb.name = "usb";
	data->usb.type = POWER_SUPPLY_TYPE_USB;
	data->usb.supplied_to = supply_list;
	data->usb.num_supplicants = ARRAY_SIZE(supply_list);
	ret = power_supply_register(&pdev->dev, &data->usb);
	if (ret)
		goto err_usb_failed;
	mutex_init(&data->lock);
	wake_lock_init(&(data->charger_plug_out_lock), WAKE_LOCK_SUSPEND,
		       "charger_plug_out_lock");
	INIT_WORK(&charging_type_notifier_work, send_usb_connect_notify);   
	
	
	usb_register_hotplug_callback(&power_cb);
	return 0;

err_usb_failed:
		power_supply_unregister(&data->ac);

err_ac_failed:

		kfree(sprdbat_data);
err_data_alloc_failed:
		sprdbat_data = NULL;

	return ret;
}


static int sprdbat_remove(struct platform_device *pdev) 
{
	struct sprdbat_drivier_data *data = platform_get_drvdata(pdev);

	power_supply_unregister(&data->ac);
	power_supply_unregister(&data->usb);

	kfree(data);
	sprdbat_data = NULL;
	return 0;	
}


static int sprdbat_resume(struct platform_device *pdev)
{
	
	return 0;
}

static int sprdbat_suspend(struct platform_device *pdev, pm_message_t state)
{
	return 0;
}


#ifdef CONFIG_OF
static const struct of_device_id battery_of_match[] = {
	{.compatible = "sprd,sprd-battery",},
	{}
};
#endif


static struct platform_driver sprdbat_driver = {
	.probe = sprdbat_probe,
	.remove = sprdbat_remove,
	.suspend = sprdbat_suspend,
	.resume = sprdbat_resume,
	.driver = {
		   .name = "sprd-battery",
#ifdef CONFIG_OF
		   .of_match_table = of_match_ptr(battery_of_match),
#endif
		   }
};


static int __init sprd_fan54015_init(void)
{
	return platform_driver_register(&sprdbat_driver);
}

static void __exit sprd_fan54015_exit(void)
{
	return platform_driver_unregister(&sprdbat_driver);
}

module_init(sprd_fan54015_init);
module_exit(sprd_fan54015_exit);

MODULE_AUTHOR("wei.peng@spreadtrum.com");
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Battery and charger driver for FAN54015");

