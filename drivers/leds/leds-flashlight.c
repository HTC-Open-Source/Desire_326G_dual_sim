/*
 * Copyright (C) 2015 Hiyoung Telecommunication Technology Co., Ltd.
    Add flashlight for HAL
 */
 

#include <linux/leds.h>
#include <linux/err.h>
#include <linux/slab.h>
#include <linux/semaphore.h>
#include <linux/device.h>
#include <linux/of_gpio.h>
#include <linux/proc_fs.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <mach/hardware.h>
#include <mach/board.h>
#include <mach/adi.h>
#include <asm/gpio.h>
#include <linux/delay.h>
#include <linux/pwm.h>
#include <linux/clk.h>
#include <linux/err.h>
#include <linux/of.h>
#include <linux/kernel.h>
#include <linux/platform_device.h>
#include <linux/fb.h>
#include <linux/io.h>

#define sprd_flashlight_DBG
#ifdef sprd_flashlight_DBG
#define ENTER printk(KERN_INFO "[sprd_flashlight_DBG] func: %s  line: %04d\n", __func__, __LINE__);
#define PRINT_DBG(x...)  printk(KERN_INFO "[sprd_flashlight_DBG] " x)
#define PRINT_INFO(x...)  printk(KERN_INFO "[sprd_flashlight_INFO] " x)
#define PRINT_WARN(x...)  printk(KERN_INFO "[sprd_flashlight_WARN] " x)
#define PRINT_ERR(format,x...)  printk(KERN_ERR "[sprd_flashlight_ERR] func: %s  line: %04d  info: " format, __func__, __LINE__, ## x)
#else
#define ENTER
#define PRINT_DBG(x...)
#define PRINT_INFO(x...)  printk(KERN_INFO "[sprd_flashlight_INFO] " x)
#define PRINT_WARN(x...)  printk(KERN_INFO "[sprd_flashlight_WARN] " x)
#define PRINT_ERR(format,x...)  printk(KERN_ERR "[sprd_flashlight_ERR] func: %s  line: %04d  info: " format, __func__, __LINE__, ## x)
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

enum sprd_led_type
{
	SPRD_LED_TYPE_FLASH,
	SPRD_LED_TYPE_TOTAL
};

static char * sprd_flashlight_name[SPRD_LED_TYPE_TOTAL] =
{
	"flashlight",	
};

struct sprd_flashlight {
	struct platform_device *dev;
	struct mutex mutex;
	struct work_struct work;
	spinlock_t value_lock;
	enum led_brightness value;
	struct led_classdev cdev;
	int suspend;

};

static struct sprd_flashlight *g_sprd_flashlight[SPRD_LED_TYPE_TOTAL];


#define to_sprd_flashlight(led_cdev) \
	container_of(led_cdev, struct sprd_flashlight, cdev)

struct sprd_pwm_flashlight_device {     
        int brightness_max;
        int brightness_min;
        int pwm_index;   
        struct clk *clk;
};
struct pwm_device * flashlight_pwn_d;
struct clk* flashlight_clk =NULL;

int sprd_flashlight_clk_init(struct platform_device *pdev)
{
	struct clk* ext_26m = NULL;
	
        char pwm_clk_name[32];

	sprintf(pwm_clk_name, "%s%d", "clk_pwm", pwm_index);
        flashlight_clk = clk_get(&pdev->dev, pwm_clk_name);
        if (IS_ERR(flashlight_clk)) {
                printk("get pwm's clk failed!\n");
                return -ENODEV;
        }

        ext_26m = clk_get(NULL, "ext_26m");
        if (IS_ERR(ext_26m)) {
                printk("get pwm's ext_26m failed!\n");
                return -ENODEV;
        }

        clk_set_parent(flashlight_clk,ext_26m);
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
                        clk_prepare_enable(flashlight_clk);
                        current_state = 1;
                }
        } else {
                if (1 == current_state) {
                        clk_disable_unprepare(flashlight_clk);
                        current_state = 0;
                }
        }

        return;
}
static void pwm_write(int index, uint32_t value, uint32_t reg)
{
        
        __raw_writel(value, SPRD_PWM_BASE + index * 0x20 + reg);
}

int sprd_flashlight_on_level(int level)
{
	printk("sprd_flashlight_on_level \n");
	
	gpio_direction_output(GPIO_CAM_FLASH_EN, 0);
	gpio_set_value(GPIO_CAM_FLASH_EN,0);
	
	


             
                pwm_clk_en(1);
		
		
		pwm_write(pwm_index, FLASH_SCALE , FLASH_PRESCALE);
                pwm_write(pwm_index, (255<<8)|FLASH_MOD_MAX, FLASH_CNT);
                pwm_write(pwm_index, FLASH_REG_MSK, FLASH_PAT_LOW);
                pwm_write(pwm_index, FLASH_REG_MSK, FLASH_PAT_HIG);
                pwm_write(pwm_index, FLASH_ENABLE, FLASH_PRESCALE);
		msleep(6);
               
                pwm_write(pwm_index, (30<<8)|FLASH_MOD_MAX, FLASH_CNT);
                
                
                
	
        
	
	
	
	
	return 0;	
}

int sprd_flashlight_close(void)
{
	printk("sprd_flashlight_close \n");
	gpio_direction_output(GPIO_CAM_FLASH_EN, 0);
	gpio_set_value(GPIO_CAM_FLASH_EN,0);

	pwm_write(pwm_index, 0 , FLASH_PRESCALE);
	
	msleep(7);

	
	
	
	pwm_clk_en(0);

	return 0;
}

static void sprd_flashlight_enable(struct sprd_flashlight *led, unsigned long  brightness)
{

	if(strcmp(led->cdev.name,sprd_flashlight_name[SPRD_LED_TYPE_FLASH]) == 0)
	{
		sprd_flashlight_on_level(brightness);
	}

	PRINT_INFO("sprd_flashlight_enable\n");

}

static void sprd_flashlight_disable(struct sprd_flashlight *led)
{

	if(strcmp(led->cdev.name,sprd_flashlight_name[SPRD_LED_TYPE_FLASH]) == 0)
	{
		sprd_flashlight_close();
	}

	PRINT_INFO("sprd_flashlight_disable\n");
}

static void sprd_flashlight_work(struct work_struct *work)
{
	struct sprd_flashlight *led = container_of(work, struct sprd_flashlight, work);
	unsigned long flags;
	unsigned long  brightness;
	
	mutex_lock(&led->mutex);
	spin_lock_irqsave(&led->value_lock, flags);
	brightness = led->value;
	spin_unlock_irqrestore(&led->value_lock, flags);
	
	if (brightness == LED_OFF) {
		sprd_flashlight_disable(led);
	}else if ((brightness > LED_OFF) && (brightness <= LED_FULL)) {
		sprd_flashlight_enable(led, brightness);	
	}else {
		
		
	}
	mutex_unlock(&led->mutex);
}

static void sprd_flashlight_set(struct led_classdev *led_cdev,
		enum led_brightness value)
{
	struct sprd_flashlight *led = to_sprd_flashlight(led_cdev);
	unsigned long flags;
	int ret;

	spin_lock_irqsave(&led->value_lock, flags);
	if((value > LED_OFF) && (value <= LED_FULL))
		{
			led->value = value;
		}
	else if (value == LED_OFF)
		{
			led->value = LED_OFF;
		}
	else
		{
			spin_unlock_irqrestore(&led->value_lock, flags);
			PRINT_WARN("Do nothing when brightness < 0 or > 255 \n");			
			return;
		}	

	spin_unlock_irqrestore(&led->value_lock, flags);

	if(1 == led->suspend) {
		PRINT_WARN("Do NOT change brightness in suspend mode\n");
		return;
	}

	schedule_work(&led->work);	
}

static void sprd_flashlight_shutdown(struct platform_device *dev)
{
	int i;

	for (i = 0; i < SPRD_LED_TYPE_TOTAL; i++)
	{
		if (!g_sprd_flashlight[i])
			continue;

		mutex_lock(&g_sprd_flashlight[i]->mutex);
		sprd_flashlight_disable(g_sprd_flashlight[i]);
		mutex_unlock(&g_sprd_flashlight[i]->mutex);
	}
}

static int sprd_flashlight_probe(struct platform_device *dev)
{
	int i;
	int ret;

	for (i = 0; i < SPRD_LED_TYPE_TOTAL; i++) 
	{
		g_sprd_flashlight[i] = kzalloc(sizeof(struct sprd_flashlight), GFP_KERNEL);

		if (g_sprd_flashlight[i] == NULL) 
		{
			dev_err(&dev->dev, "No memory for device\n");
			ret = -ENOMEM;
			goto err;
		}
		g_sprd_flashlight[i]->cdev.brightness_set = sprd_flashlight_set;
		g_sprd_flashlight[i]->cdev.blink_set = NULL;
		g_sprd_flashlight[i]->cdev.name = sprd_flashlight_name[i];
		g_sprd_flashlight[i]->cdev.brightness_get = NULL;

		spin_lock_init(&g_sprd_flashlight[i]->value_lock);
		mutex_init(&g_sprd_flashlight[i]->mutex);
		INIT_WORK(&g_sprd_flashlight[i]->work, sprd_flashlight_work);
		g_sprd_flashlight[i]->value = LED_OFF;

		ret = led_classdev_register(&dev->dev, &g_sprd_flashlight[i]->cdev);
		if (ret < 0) 
		{
			goto err;
		}

		g_sprd_flashlight[i]->value = 0;
		g_sprd_flashlight[i]->suspend = 0;
		
		sprd_flashlight_clk_init(dev);
	}

	return 0;
err:
	if (i) 
	{
		for (i = i-1; i >=0; i--) 
		{
			if (!g_sprd_flashlight[i])
				continue;
			led_classdev_unregister(&g_sprd_flashlight[i]->cdev);
			kfree(g_sprd_flashlight[i]);
			g_sprd_flashlight[i] = NULL;
		}
	}

	return ret;
}

static int sprd_flashlight_remove(struct platform_device *dev)
{
	int i;

	for (i = 0; i < SPRD_LED_TYPE_TOTAL; i++)
	{
		if (!g_sprd_flashlight[i])
			continue;

		led_classdev_unregister(&g_sprd_flashlight[i]->cdev);
		g_sprd_flashlight[i]->value = LED_OFF;
		sprd_flashlight_disable(g_sprd_flashlight[i]);
		cancel_work_sync(&g_sprd_flashlight[i]->work);
		kfree(g_sprd_flashlight[i]);
		g_sprd_flashlight[i] = NULL;
	}

	return 0;
}

static const struct of_device_id flashlight_of_match[] = {
	{ .compatible = "sprd,flashlight", },
	{ }
};

static struct platform_driver sprd_flashlight_driver = {
	.driver = {
		.name  = "flashlight",
		.owner = THIS_MODULE,
		.of_match_table = flashlight_of_match,
	},
	.probe    = sprd_flashlight_probe,
	.remove   = sprd_flashlight_remove,
	.shutdown = sprd_flashlight_shutdown,
};

module_platform_driver(sprd_flashlight_driver);

MODULE_AUTHOR("XXX");
MODULE_DESCRIPTION("Sprd flashlight driver");
MODULE_LICENSE("GPL");
MODULE_ALIAS("platform:flashlight");
