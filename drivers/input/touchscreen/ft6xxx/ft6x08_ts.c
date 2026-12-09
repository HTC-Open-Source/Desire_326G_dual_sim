/* drivers/input/touchscreen/ft5x06_ts.c
 *
 * FocalTech ft6x08 TouchScreen driver.
 *
 * Copyright (c) 2010  Focal tech Ltd.
 *
 * This software is licensed under the terms of the GNU General Public
 * License version 2, as published by the Free Software Foundation, and
 * may be copied, distributed, and modified under those terms.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 */

#include <linux/i2c.h>
#include <linux/input.h>
#include <linux/init.h>
#include <linux/i2c/ft6x08_ts.h>
#include <linux/earlysuspend.h>
#include <linux/delay.h>
#include <linux/slab.h>
#include <linux/interrupt.h>
#include <mach/irqs.h>
#include <linux/kernel.h>
#include <linux/semaphore.h>
#include <linux/mutex.h>
#include <linux/module.h>
#include <linux/gpio.h>
#include <linux/syscalls.h>
#include <linux/unistd.h>
#include <linux/uaccess.h>
#include <linux/fs.h>
#include <linux/string.h>
#include <linux/timer.h>
#include <linux/of_device.h>
#include <linux/of_address.h>
#include <linux/of_gpio.h>
#include <linux/regulator/consumer.h>
#include <mach/regulator.h>


#define FTS_CTL_IIC
#define SYSFS_DEBUG
#define FTS_APK_DEBUG
#ifdef FTS_CTL_IIC
#include <linux/i2c/focaltech_ctl.h>
#endif
#ifdef SYSFS_DEBUG
#include "ft6x08_ex_fun.h"
#endif
struct ts_event {
	u16 au16_x[CFG_MAX_TOUCH_POINTS];	
	u16 au16_y[CFG_MAX_TOUCH_POINTS];	
	u8 au8_touch_event[CFG_MAX_TOUCH_POINTS];	
	u8 au8_finger_id[CFG_MAX_TOUCH_POINTS];	
	u16 pressure;
	u8 touch_point;
};

struct ft6x08_ts_data {
	unsigned int irq;
	unsigned int x_max;
	unsigned int y_max;
	struct i2c_client *client;
	struct input_dev *input_dev;
	struct ts_event event;
	struct ft6x08_platform_data *pdata;
#ifdef CONFIG_PM
	struct early_suspend *early_suspend;
#endif
};

#define FTS_POINT_UP		0x01
#define FTS_POINT_DOWN		0x00
#define FTS_POINT_CONTACT	0x02


/*
*ft6x08_i2c_Read-read data and write data by i2c
*@client: handle of i2c
*@writebuf: Data that will be written to the slave
*@writelen: How many bytes to write
*@readbuf: Where to store data read from slave
*@readlen: How many bytes to read
*
*Returns negative errno, else the number of messages executed
*
*
*/
int ft6x08_i2c_Read(struct i2c_client *client, char *writebuf,
		    int writelen, char *readbuf, int readlen)
{
	int ret;

	if (writelen > 0) {
		struct i2c_msg msgs[] = {
			{
			 .addr = client->addr,
			 .flags = 0,
			 .len = writelen,
			 .buf = writebuf,
			 },
			{
			 .addr = client->addr,
			 .flags = I2C_M_RD,
			 .len = readlen,
			 .buf = readbuf,
			 },
		};
		ret = i2c_transfer(client->adapter, msgs, 2);
		if (ret < 0)
			dev_err(&client->dev, "f%s: i2c read error.\n",
				__func__);
	} else {
		struct i2c_msg msgs[] = {
			{
			 .addr = client->addr,
			 .flags = I2C_M_RD,
			 .len = readlen,
			 .buf = readbuf,
			 },
		};
		ret = i2c_transfer(client->adapter, msgs, 1);
		if (ret < 0)
			dev_err(&client->dev, "%s:i2c read error.\n", __func__);
	}
	return ret;
}
int ft6x08_i2c_Write(struct i2c_client *client, char *writebuf, int writelen)
{
	int ret;

	struct i2c_msg msg[] = {
		{
		 .addr = client->addr,
		 .flags = 0,
		 .len = writelen,
		 .buf = writebuf,
		 },
	};

	ret = i2c_transfer(client->adapter, msg, 1);
	if (ret < 0)
		dev_err(&client->dev, "%s i2c write error.\n", __func__);

	return ret;
}

static void ft6x08_ts_release(struct ft6x08_ts_data *data)
{
	input_report_key(data->input_dev, BTN_TOUCH, 1);
	input_report_abs(data->input_dev, ABS_MT_TOUCH_MAJOR, 0);
	input_sync(data->input_dev);
}

static int ft6x08_read_Touchdata(struct ft6x08_ts_data *data)
{
	struct ts_event *event = &data->event;
	u8 buf[POINT_READ_BUF] = { 0 };
	int ret = -1;
	int i = 0;
	u8 pointid = FT_MAX_ID;

	ret = ft6x08_i2c_Read(data->client, buf, 1, buf, POINT_READ_BUF);
	if (ret < 0) {
		dev_err(&data->client->dev, "%s read touchdata failed.\n",
			__func__);
		return ret;
	}
	memset(event, 0, sizeof(struct ts_event));

	

	event->touch_point = 0;
	for (i = 0; i < CFG_MAX_TOUCH_POINTS; i++) {
	
		pointid = (buf[FT_TOUCH_ID_POS + FT_TOUCH_STEP * i]) >> 4;
		if (pointid >= FT_MAX_ID)
			break;
		else
			event->touch_point++;
		event->au16_x[i] =
		    (s16) (buf[FT_TOUCH_X_H_POS + FT_TOUCH_STEP * i] & 0x0F) <<
		    8 | (s16) buf[FT_TOUCH_X_L_POS + FT_TOUCH_STEP * i];
		event->au16_y[i] =
		    (s16) (buf[FT_TOUCH_Y_H_POS + FT_TOUCH_STEP * i] & 0x0F) <<
		    8 | (s16) buf[FT_TOUCH_Y_L_POS + FT_TOUCH_STEP * i];
		event->au8_touch_event[i] =
		    buf[FT_TOUCH_EVENT_POS + FT_TOUCH_STEP * i] >> 6;
		event->au8_finger_id[i] =
		    (buf[FT_TOUCH_ID_POS + FT_TOUCH_STEP * i]) >> 4;
	}
	
	event->pressure = FT_PRESS;

	return 0;
}

static void ft6x08_report_value(struct ft6x08_ts_data *data)
{
	struct ts_event *event = &data->event;
	int i = 0;
	int up_point = 0;
	
    input_report_key(data->input_dev, BTN_TOUCH, 1);
	for (i = 0; i < event->touch_point; i++) {
		
		if (event->au16_x[i] < data->x_max && event->au16_y[i] < data->y_max) {
			input_report_key(data->input_dev, BTN_TOUCH, 1);
			input_report_abs(data->input_dev, ABS_MT_POSITION_X,
					 event->au16_x[i]);
			input_report_abs(data->input_dev, ABS_MT_POSITION_Y,
					 event->au16_y[i]);
			input_report_abs(data->input_dev, ABS_MT_PRESSURE,
					 event->pressure);
			input_report_abs(data->input_dev, ABS_MT_TRACKING_ID,
					 event->au8_finger_id[i]);
			if (event->au8_touch_event[i] == FTS_POINT_DOWN || event->au8_touch_event[i] == FTS_POINT_CONTACT){
				input_report_abs(data->input_dev,
						 ABS_MT_TOUCH_MAJOR,
						 event->pressure);
				input_report_abs(data->input_dev, ABS_MT_WIDTH_MAJOR, 1);
			}
			else {
				input_report_abs(data->input_dev,
						 ABS_MT_TOUCH_MAJOR, 0);
				input_report_abs(data->input_dev, ABS_MT_WIDTH_MAJOR, 0);
				input_report_key(data->input_dev, BTN_TOUCH, 0);
				up_point++;
			}
			
			
		}

		input_mt_sync(data->input_dev);
	}
	if (event->touch_point > 0)
		input_sync(data->input_dev);

	if (event->touch_point == 0)
		ft6x08_ts_release(data);

}

static irqreturn_t ft6x08_ts_interrupt(int irq, void *dev_id)
{
	struct ft6x08_ts_data *ft6x08_ts = dev_id;
	int ret = 0;
	disable_irq_nosync(ft6x08_ts->irq);

	ret = ft6x08_read_Touchdata(ft6x08_ts);
	if (ret == 0)
		ft6x08_report_value(ft6x08_ts);

	enable_irq(ft6x08_ts->irq);

	return IRQ_HANDLED;
}

#ifdef CONFIG_OF
static struct ft6x08_platform_data * ft6x08_ts_parse_dt(struct device *dev)
{
	struct ft6x08_platform_data *pdata;
	struct device_node *np = dev->of_node;
	int ret;

	pdata = kzalloc(sizeof(*pdata), GFP_KERNEL);
	if (!pdata) {
		dev_err(dev, "Could not allocate struct msg_ts_platform_data");
		return NULL;
	}
	pdata->reset = of_get_gpio(np, 0);
	if(pdata->reset < 0){
		dev_err(dev, "fail to get reset_gpio_number\n");
		goto fail;
	}
	pdata->irq = of_get_gpio(np, 1);
	if(pdata->irq < 0){
		dev_err(dev, "fail to get irq_gpio_number\n");
		goto fail;
	}
	ret = of_property_read_u32(np, "TP_MAX_X", &pdata->x_max);
	if(ret){
		dev_err(dev, "fail to get TP_MAX_X\n");
		goto fail;
	}
	ret = of_property_read_u32(np, "TP_MAX_Y", &pdata->y_max);
	if(ret){
		dev_err(dev, "fail to get TP_MAX_Y\n");
		goto fail;
	} 

	return pdata;
fail:
	kfree(pdata);

	return NULL;
}
#endif


static int ft6x08_ts_probe(struct i2c_client *client,
			   const struct i2c_device_id *id)
{
if(client == NULL || id == NULL){
	printk(KERN_WARNING"1%s\n", __func__);
	return -1;

}
	struct regulator *reg_vdd;

	struct ft6x08_platform_data *pdata =
	    (struct ft6x08_platform_data *)client->dev.platform_data;
	struct ft6x08_ts_data *ft6x08_ts;
	struct input_dev *input_dev;
	int err = 0;
	unsigned char uc_reg_value;
	unsigned char uc_reg_addr;
	printk(KERN_WARNING"2%s\n", __func__);
	
	
 #ifdef CONFIG_OF
		struct device_node *np = client->dev.of_node;
		if (np && !pdata){
			pdata = ft6x08_ts_parse_dt(&client->dev);
			if(pdata){
				client->dev.platform_data = pdata;
			}
			else{
				   dev_err(&client->dev, "Failed to allocate driver data!\n");
				err = -ENOMEM;
				goto exit_check_functionality_failed;
			}
		}
#endif
	

	if (!i2c_check_functionality(client->adapter, I2C_FUNC_I2C)) {
		err = -ENODEV;
		printk(KERN_WARNING"3%s\n", __func__);
		goto exit_check_functionality_failed;
	}

	ft6x08_ts = kzalloc(sizeof(struct ft6x08_ts_data), GFP_KERNEL);

	if (!ft6x08_ts) {
		err = -ENOMEM;
		printk(KERN_WARNING"4%s\n", __func__);
		goto exit_alloc_data_failed;
	}
	
	err = gpio_request(pdata->irq, "ft6x08 irq");
	if (err < 0) {
		dev_err(&client->dev, "%s:failed to set gpio irq.\n",
			__func__);
		printk(KERN_WARNING"5%s\n", __func__);
		goto exit_request_reset;
	}
		
	gpio_direction_input(pdata->irq); 
	client->irq = gpio_to_irq(pdata->irq);

	
	i2c_set_clientdata(client, ft6x08_ts);
	ft6x08_ts->irq = client->irq;
	ft6x08_ts->client = client;
	ft6x08_ts->pdata = pdata;
	ft6x08_ts->x_max = pdata->x_max - 1;
	ft6x08_ts->y_max = pdata->y_max - 1;
#ifdef CONFIG_PM
	printk("60%s, pdata->reset=%d, pdata->irq=%d\n", __func__, pdata->reset,pdata->irq);

	err = gpio_request(pdata->reset, "ft6x08 reset");
	if (err < 0) {
		dev_err(&client->dev, "%s:failed to set gpio reset.\n",
			__func__);
		printk(KERN_WARNING"5%s\n", __func__);
		goto exit_request_reset;
	}
#endif

	reg_vdd = regulator_get(&client->dev, "vdd28");
		if (!WARN(IS_ERR(reg_vdd), "[FST] ft5x0x_ts_hw_init regulator: failed to get vdd28.\n")) {
			regulator_set_voltage(reg_vdd, 2800000, 2800000);
			regulator_enable(reg_vdd);
		} else {
			printk("15 %s vdd error\n", __func__);
		}

	printk("60%s, client->irq=%d\n", __func__, client->irq);

	gpio_direction_output(pdata->reset, 1);
	msleep(1);
	gpio_set_value(pdata->reset, 0);
	msleep(10);
	gpio_set_value(pdata->reset, 1);
	msleep(200);



	input_dev = input_allocate_device();
	if (!input_dev) {
		err = -ENOMEM;
		dev_err(&client->dev, "failed to allocate input device\n");
		printk(KERN_WARNING"7%s\n", __func__);
		goto exit_input_dev_alloc_failed;
	}

	ft6x08_ts->input_dev = input_dev;

	set_bit(BTN_TOUCH, input_dev->keybit);	
	set_bit(ABS_MT_TOUCH_MAJOR, input_dev->absbit);
	set_bit(ABS_MT_POSITION_X, input_dev->absbit);
	set_bit(ABS_MT_POSITION_Y, input_dev->absbit);
	set_bit(ABS_MT_PRESSURE, input_dev->absbit);
	set_bit(ABS_MT_WIDTH_MAJOR, input_dev->absbit);
	input_set_abs_params(input_dev,
			     ABS_MT_POSITION_X, 0, ft6x08_ts->x_max, 0, 0);
	input_set_abs_params(input_dev,
			     ABS_MT_POSITION_Y, 0, ft6x08_ts->y_max, 0, 0);
	input_set_abs_params(input_dev, ABS_MT_TOUCH_MAJOR, 0, PRESS_MAX, 0, 0);
	input_set_abs_params(input_dev, ABS_MT_PRESSURE, 0, PRESS_MAX, 0, 0);
	input_set_abs_params(input_dev,
			     ABS_MT_TRACKING_ID, 0, CFG_MAX_TOUCH_POINTS, 0, 0);
	input_set_abs_params(input_dev, ABS_MT_WIDTH_MAJOR, 0, 200, 0, 0);

	set_bit(EV_KEY, input_dev->evbit);
	set_bit(EV_ABS, input_dev->evbit);

	input_dev->name = FT6X08_NAME;
	err = input_register_device(input_dev);
	if (err) {
		dev_err(&client->dev,
			"ft6x08_ts_probe: failed to register input device: %s\n",
			dev_name(&client->dev));
		printk(KERN_WARNING"8%s\n", __func__);
		goto exit_input_register_device_failed;
	}
	
	msleep(150);
	
	printk("61 %s\n", __func__);


	
	uc_reg_addr = FT6x08_REG_FW_VER;
	ft6x08_i2c_Read(client, &uc_reg_addr, 1, &uc_reg_value, 1);
	dev_dbg(&client->dev, "[FTS] Firmware version = 0x%x\n", uc_reg_value);

	uc_reg_addr = FT6x08_REG_POINT_RATE;
	ft6x08_i2c_Read(client, &uc_reg_addr, 1, &uc_reg_value, 1);
	dev_dbg(&client->dev, "[FTS] report rate is %dHz.\n",
		uc_reg_value * 10);

	uc_reg_addr = FT6x08_REG_THGROUP;
	ft6x08_i2c_Read(client, &uc_reg_addr, 1, &uc_reg_value, 1);
	dev_dbg(&client->dev, "[FTS] touch threshold is %d.\n",
		uc_reg_value * 4);

	err = request_irq(client->irq, ft6x08_ts_interrupt,
							IRQF_TRIGGER_FALLING | IRQF_ONESHOT, client->name, ft6x08_ts);  
	if (err < 0) {
		dev_err(&client->dev, "ft6x08_probe: request irq failed\n");
		printk(KERN_WARNING"6%s\n", __func__);
		goto exit_irq_request_failed;
	}
	disable_irq(client->irq);
#ifdef SYSFS_DEBUG
	ft6x08_create_sysfs(client);
#endif

#ifdef FTS_CTL_IIC
	if (ft_rw_iic_drv_init(client) < 0)
		dev_err(&client->dev, "%s:[FTS] create fts control iic driver failed\n",
				__func__);
#endif
	enable_irq(client->irq);
	return 0;

exit_input_register_device_failed:
	input_free_device(input_dev);

exit_input_dev_alloc_failed:
	free_irq(client->irq, ft6x08_ts);
#ifdef CONFIG_PM
exit_request_reset:
	gpio_free(ft6x08_ts->pdata->reset);
#endif

exit_irq_request_failed:
	i2c_set_clientdata(client, NULL);
	kfree(ft6x08_ts);

exit_alloc_data_failed:
exit_check_functionality_failed:
	return err;
}

#ifdef CONFIG_PM
static void ft6x08_ts_suspend(struct early_suspend *handler)
{
	struct ft6x08_ts_data *ts = container_of(handler, struct ft6x08_ts_data,
						early_suspend);

	dev_dbg(&ts->client->dev, "[FTS]ft6x08 suspend\n");
	disable_irq(ts->pdata->irq);
}

static void ft6x08_ts_resume(struct early_suspend *handler)
{
	struct ft6x08_ts_data *ts = container_of(handler, struct ft6x08_ts_data,
						early_suspend);

	dev_dbg(&ts->client->dev, "[FTS]ft6x08 resume.\n");
	gpio_set_value(ts->pdata->reset, 0);
	msleep(20);
	gpio_set_value(ts->pdata->reset, 1);
	enable_irq(ts->pdata->irq);
}
#else
#define ft6x08_ts_suspend	NULL
#define ft6x08_ts_resume		NULL
#endif

static int ft6x08_ts_remove(struct i2c_client *client)
{
	struct ft6x08_ts_data *ft6x08_ts;
	ft6x08_ts = i2c_get_clientdata(client);
	input_unregister_device(ft6x08_ts->input_dev);
	#ifdef CONFIG_PM
	gpio_free(ft6x08_ts->pdata->reset);
	#endif

	#ifdef SYSFS_DEBUG
	ft6x08_release_sysfs(client);
	#endif
	#ifdef FTS_CTL_IIC
	ft_rw_iic_drv_exit();
	#endif
	free_irq(client->irq, ft6x08_ts);
	kfree(ft6x08_ts);
	i2c_set_clientdata(client, NULL);
	return 0;
}

static const struct i2c_device_id ft6x08_ts_id[] = {
	{FT6X08_NAME, 0x38},
	{}
};

MODULE_DEVICE_TABLE(i2c, ft6x08_ts_id);

static struct i2c_driver ft6x08_ts_driver = {
	.probe = ft6x08_ts_probe,
	.remove = ft6x08_ts_remove,
	.id_table = ft6x08_ts_id,
	.suspend = ft6x08_ts_suspend,
	.resume = ft6x08_ts_resume,
	.driver = {
		   .name = FT6X08_NAME,
		   .owner = THIS_MODULE,
		   },
};

static int __init ft6x08_ts_init(void)
{
	int ret;
	ret = i2c_add_driver(&ft6x08_ts_driver);
	if (ret) {
		printk(KERN_WARNING "Adding ft6x08 driver failed "
		       "(errno = %d)\n", ret);
	} else {
		pr_info("Successfully added driver %s\n",
			ft6x08_ts_driver.driver.name);
	}
	return ret;
}

static void __exit ft6x08_ts_exit(void)
{
	i2c_del_driver(&ft6x08_ts_driver);
}

module_init(ft6x08_ts_init);
module_exit(ft6x08_ts_exit);

MODULE_AUTHOR("<luowj>");
MODULE_DESCRIPTION("FocalTech ft6x08 TouchScreen driver");
MODULE_LICENSE("GPL");
