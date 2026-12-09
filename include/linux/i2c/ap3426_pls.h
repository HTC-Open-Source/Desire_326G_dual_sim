#ifndef __AP3426_PLS_H__
#define __AP3426_PLS_H__

#include <linux/types.h>
#include <linux/ioctl.h>


#define AP3426_PLS_DEVICE 		"ap3426"
#define AP3426_PLS_INPUT_DEV	"proximity"
#define AP3426_PLS_ADDRESS		0x1E
#define AP3426_PLS_RETRY_COUNT	3

#define LTR_IOCTL_MAGIC 				0x1C
#define LTR_IOCTL_GET_PFLAG  			_IOR(LTR_IOCTL_MAGIC, 1, int)
#define LTR_IOCTL_GET_LFLAG  			_IOR(LTR_IOCTL_MAGIC, 2, int)
#define LTR_IOCTL_SET_PFLAG  			_IOW(LTR_IOCTL_MAGIC, 3, int)
#define LTR_IOCTL_SET_LFLAG  			_IOW(LTR_IOCTL_MAGIC, 4, int)
#define LTR_IOCTL_GET_DATA  			_IOW(LTR_IOCTL_MAGIC, 5, unsigned char)

#define AP3426_RAN_COMMAND	0x10
#define AP3426_RAN_MASK		0x30
#define AP3426_RAN_SHIFT	(4)

#define AP3426_AIF_COMMAND	0x14
#define AP3426_AIF_MASK		0x3f
#define AP3426_AIF_SHIFT	(0)

#define AP3426_PIF_COMMAND	0x26
#define AP3426_PIF_MASK		0x3f
#define AP3426_PIF_SHIFT	(0)

#define AP3426_MODE_COMMAND	0x00
#define AP3426_MODE_MASK	0x07
#define AP3426_MODE_SHIFT	(0)

#define	AP3426_ADC_LSB		0x0c
#define	AP3426_ADC_MSB		0x0d

#define	AP3426_PX_LSB		0x0e
#define	AP3426_PX_MSB		0x0f
#define	AP3426_PX_LSB_MASK	0xff
#define	AP3426_PX_MSB_MASK	0x02

#define AP3426_OBJ_COMMAND	0x01
#define AP3426_OBJ_MASK		0x10
#define AP3426_OBJ_SHIFT	(7)

#define AP3426_INT_COMMAND	0x01
#define AP3426_INT_SHIFT	(0)
#define AP3426_INT_MASK		0x03
#define AP3426_INT_PMASK		0x02
#define AP3426_INT_AMASK		0x01

#define AP3426_ALS_LTHL			0x1a
#define AP3426_ALS_LTHL_SHIFT	(0)
#define AP3426_ALS_LTHL_MASK	0xff

#define AP3426_ALS_LTHH			0x1b
#define AP3426_ALS_LTHH_SHIFT	(0)
#define AP3426_ALS_LTHH_MASK	0xff

#define AP3426_ALS_HTHL			0x1c
#define AP3426_ALS_HTHL_SHIFT	(0)
#define AP3426_ALS_HTHL_MASK	0xff

#define AP3426_ALS_HTHH			0x1d
#define AP3426_ALS_HTHH_SHIFT	(0)
#define AP3426_ALS_HTHH_MASK	0xff

#define AP3426_PX_LTHL			0x2a
#define AP3426_PX_LTHL_SHIFT	(0)
#define AP3426_PX_LTHL_MASK		0x03

#define AP3426_PX_LTHH			0x2b
#define AP3426_PX_LTHH_SHIFT	(0)
#define AP3426_PX_LTHH_MASK		0xff

#define AP3426_PX_HTHL			0x2c
#define AP3426_PX_HTHL_SHIFT	(0)
#define AP3426_PX_HTHL_MASK		0x03

#define AP3426_PX_HTHH			0x2d
#define AP3426_PX_HTHH_SHIFT	(0)
#define AP3426_PX_HTHH_MASK		0xff

#define AP3426_PX_CONFIGURE	0x20

#define AP3426_PX_LED		0x21
#define AP3426_PX_LED_SHIFT  (0)
#define AP3426_PX_LED_MASK	0x03

#define LSC_DBG
#ifdef LSC_DBG
#define LDBG(s,args...)	{printk("LDBG: func [%s], line [%d], ",__func__,__LINE__); printk(s,## args);}
#else
#define LDBG(s,args...) {}
#endif

#define AP3426_PLS_BOTH_ACTIVE		0x03
#define AP3426_PLS_ALPS_ACTIVE		0x01
#define AP3426_PLS_PXY_ACTIVE			0x02
#define AP3426_PLS_BOTH_DEACTIVE	0x00



#define AP3212B_NUM_CACHABLE_REGS	23
#define AP3216C_NUM_CACHABLE_REGS	26
#define AP3426_NUM_CACHABLE_REGS 29


typedef enum _SENSOR_TYPE{
	AP3426_PLS_ALPS=0,
	AP3426_PLS_PXY,
	AP3426_PLS_BOTH,
}SENSOR_TYPE;



struct ap3426_pls_platform_data {
        int irq_gpio_number;
};

#define ADD_TO_IDX(addr,idx)	{														\
									int i;												\
									for(i = 0; i < reg_num; i++)						\
									{													\
										if (addr == reg_array[i])						\
										{												\
											idx = i;									\
											break;										\
										}												\
									}													\

#endif


