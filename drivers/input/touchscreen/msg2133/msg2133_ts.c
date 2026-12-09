
#include <linux/module.h>
#include <linux/moduleparam.h>
#include <linux/kernel.h>
#include <linux/input.h>
#include <linux/interrupt.h>
#include <linux/i2c.h>
#include <linux/timer.h>
#include <linux/gpio.h>

#include <linux/sysfs.h>
#include <linux/init.h>
#include <linux/mutex.h>
#include <mach/gpio.h>
#include <linux/spinlock.h>
#include <linux/delay.h>
#include <linux/slab.h>

#include <linux/syscalls.h>
#include <linux/file.h>
#include <linux/fs.h>
#include <linux/fcntl.h>
#include <linux/string.h>
#include <asm/unistd.h>
#include <linux/cdev.h>
#include <asm/uaccess.h>
#include <linux/earlysuspend.h>
#include <linux/input.h>
#include <mach/regulator.h>
#include <linux/regulator/consumer.h>

#include <linux/of_device.h>
#include <linux/of_address.h>
#include <linux/of_gpio.h>


#if defined(__MSTAR_CTP_PS_ENABLE__)
#include <linux/miscdevice.h>
#endif

#include <linux/i2c/msg2133_ts.h>


#define I2C_BOARD_INFO_METHOD   1
#define CTP_AUTHORITY		0777	

#define TYN_VIRTAUL_KEY_FRAMEWORK     
#define u8         unsigned char
#define u32        unsigned int
#define s32        signed int

#define REPORT_PACKET_LENGTH    (8)
#define MSG21XX_INT_GPIO       (0xff)        
#define MSG21XX_RESET_GPIO     (0xff)

#define MS_TS_MSG21XX_X_MAX   (480)
#define MS_TS_MSG21XX_Y_MAX   (854)

#define	TYN_TOUCH_FMUPGRADE 0x6501
#define	TYN_TOUCH_FWVER     (TYN_TOUCH_FMUPGRADE +1 )
#define	NV_TOUCH_FT
#define TYN_TOUCH_FOCALTECH    1

static int debug_level=0;
#define MSG21XX_PRINT(format, ...)	\
	if(debug_level == 1)	\
		printk(KERN_ERR "MSG21XX " format "\n", ## __VA_ARGS__)

struct ty_touch_fmupgrade_S
{
  unsigned int	touchType;
  unsigned long ulCRC;
  unsigned long ulReserved;
  unsigned long bufLength;
  void* 		bufAddr;
};
static struct touch_ctrl_dev
{
  dev_t devno;
  struct cdev cdev;
  struct class *class;
}ty_touch_ctrl;

struct msg_ts_struct{
	int msg_irq;
	int suspend_flag;
	bool exiting;
	struct i2c_client 		*client;
	struct input_dev 		*input;
	struct regulator		*reg_vdd;
	struct i2c_client 		*this_client;
	struct early_suspend	msg_early_suspend;
	struct msg_ts_platform_data	*platform_data;
	struct workqueue_struct *ts_workqueue;
	struct work_struct 	pen_event_work;
};


static int msg21xx_irq = 0;
static struct msg_ts_struct     *msg21xx_i2c_client;
static struct work_struct    msg21xx_wq;
static int msg21xx_rst_pin = 0;

#ifdef CONFIG_HAS_EARLYSUSPEND                     
static struct early_suspend  early_suspend;
#endif
static struct input_dev     *input = NULL;

struct mstar_tp_irq_status {
	volatile unsigned long irqen;
};
static struct mstar_tp_irq_status mstar_tp_status;

struct msg21xx_ts_data
{
	uint16_t            addr;
	struct i2c_client  *client;
	struct input_dev   *input_dev;
	int                 use_irq;
	struct work_struct  work;
	int (*power)(int on);
	int (*get_int_status)(void);
	void (*reset_ic)(void);
};


#define MAX_TOUCH_FINGER 2
typedef struct
{
    u16 X;
    u16 Y;
} TouchPoint_t;

typedef struct
{
    u8 nTouchKeyMode;
    u8 nTouchKeyCode;
    u8 nFingerNum;
    TouchPoint_t Point[MAX_TOUCH_FINGER];
} TouchScreenInfo_t;

static unsigned char msg3122x_type = 0;

#if defined(__MSTAR_CTP_PS_ENABLE__)
#define MstarALSPS_DEVICE_NAME 		        "ltr_558als"
#define MstarALSPS_INPUT_NAME  	        "alps_pxy"

#define LTR_IOCTL_MAGIC 				0x1C
#define LTR_IOCTL_GET_PFLAG  			_IOR(LTR_IOCTL_MAGIC, 1, int)
#define LTR_IOCTL_GET_LFLAG  			_IOR(LTR_IOCTL_MAGIC, 2, int)
#define LTR_IOCTL_SET_PFLAG  			_IOW(LTR_IOCTL_MAGIC, 3, int)
#define LTR_IOCTL_SET_LFLAG  			_IOW(LTR_IOCTL_MAGIC, 4, int)
#define LTR_IOCTL_GET_DATA  			_IOW(LTR_IOCTL_MAGIC, 5, unsigned char)
#define LTR_IOCTL_SET_LFLAG1                    _IOW(LTR_IOCTL_MAGIC, 15, int)


static int ps_state = 1;
static int mstar2133_pls_opened=0;
static int mstar2133_pls_status=0;
static int mstar2133_pls_enable_is_ok=0;
struct input_dev *input_dev;
struct timer_list ps_timer;
static bool  msg2133_ps_mode_enable(bool enable);
#endif	

#define	__FIRMWARE_UPDATE__

#define FW_ADDR_MSG21XX   (0xC4>>1)
#define FW_ADDR_MSG21XX_TP   (0x4C>>1)
#define FW_UPDATE_ADDR_MSG21XX   (0x92>>1)
static  char *fw_version;
u32 crc_tab[256];

static unsigned short major_version;
static unsigned short minor_version;
static u8 temp[94][1024];
static int FwDataCnt;
struct class *firmware_class;
struct device *firmware_cmd_dev;

static int touch_ctrl_init(void *touch);
static int  msg21xx_config_irq_pins(int gpio_irq);
static void msg21xx_reset(int);
static void msg21xx_poweron(struct regulator *reg_vdd);
static void msg21xx_ts_pininit(int, int);
static int HalTscrCReadI2CSeq(u8 addr, u8* read_data, u8 size)
{
   
   	int rc;

	struct i2c_msg msgs[] =
    {
		{
			.addr = addr,
			.flags = I2C_M_RD,
			.len = size,
			.buf = read_data,
		},
	};

	rc = i2c_transfer(msg21xx_i2c_client->client->adapter, msgs, 1);
	if( rc < 0 )
    {
		printk("HalTscrCReadI2CSeq error %d\n", rc);
	}
	return rc;
}

static int HalTscrCDevWriteI2CSeq(u8 addr, u8* data, u16 size)
{
    
   	int rc;

	struct i2c_msg msgs[] =
    {
		{
			.addr = addr,
			.flags = 0,
			.len = size,
			.buf = data,
		},
	};
	rc = i2c_transfer(msg21xx_i2c_client->client->adapter, msgs, 1);
	if( rc < 0 )
    {
		printk("HalTscrCDevWriteI2CSeq error %d,addr = %d\n", rc,addr);
	}
	return rc;
}

static void dbbusDWIICEnterSerialDebugMode(void)
{
    u8 data[5];

    
    data[0] = 0x53;
    data[1] = 0x45;
    data[2] = 0x52;
    data[3] = 0x44;
    data[4] = 0x42;
    HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, data, 5);
}

static void dbbusDWIICStopMCU(void)
{
    u8 data[1];

    
    data[0] = 0x37;
    HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, data, 1);
}

static void dbbusDWIICIICUseBus(void)
{
    u8 data[1];

    
    data[0] = 0x35;
    HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, data, 1);
}

static void dbbusDWIICIICReshape(void)
{
    u8 data[1];

    
    data[0] = 0x71;
    HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, data, 1);
}

static void dbbusDWIICIICNotUseBus(void)
{
    u8 data[1];

    
    data[0] = 0x34;
    HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, data, 1);
}

static void dbbusDWIICNotStopMCU(void)
{
    u8 data[1];

    
    data[0] = 0x36;
    HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, data, 1);
}

static void dbbusDWIICExitSerialDebugMode(void)
{
    u8 data[1];

    
    data[0] = 0x45;
    HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, data, 1);

    
    
}

static void drvISP_EntryIspMode(void)
{
    u8 bWriteData[5] =
    {
        0x4D, 0x53, 0x54, 0x41, 0x52
    };

    HalTscrCDevWriteI2CSeq(FW_UPDATE_ADDR_MSG21XX, bWriteData, 5);
}

static u8 drvISP_Read(u8 n, u8* pDataToRead)    
{
    u8 Read_cmd = 0x11;
    unsigned char dbbus_rx_data[2] = {0};
    HalTscrCDevWriteI2CSeq(FW_UPDATE_ADDR_MSG21XX, &Read_cmd, 1);
    udelay(100);        
    if (n == 1)
    {
        HalTscrCReadI2CSeq(FW_UPDATE_ADDR_MSG21XX, &dbbus_rx_data[0], 2);
        *pDataToRead = dbbus_rx_data[0];
    }
    else
    {
        HalTscrCReadI2CSeq(FW_UPDATE_ADDR_MSG21XX, pDataToRead, n);
    }

    return 0;
}

static void drvISP_WriteEnable(void)
{
    u8 bWriteData[2] =
    {
        0x10, 0x06
    };
    u8 bWriteData1 = 0x12;
    HalTscrCDevWriteI2CSeq(FW_UPDATE_ADDR_MSG21XX, bWriteData, 2);
    HalTscrCDevWriteI2CSeq(FW_UPDATE_ADDR_MSG21XX, &bWriteData1, 1);
}


static void drvISP_ExitIspMode(void)
{
    u8 bWriteData = 0x24;
    HalTscrCDevWriteI2CSeq(FW_UPDATE_ADDR_MSG21XX, &bWriteData, 1);
}

static u8 drvISP_ReadStatus(void)
{
    u8 bReadData = 0;
    u8 bWriteData[2] =
    {
        0x10, 0x05
    };
    u8 bWriteData1 = 0x12;

    HalTscrCDevWriteI2CSeq(FW_UPDATE_ADDR_MSG21XX, bWriteData, 2);
    udelay(100);        
    drvISP_Read(1, &bReadData);
    HalTscrCDevWriteI2CSeq(FW_UPDATE_ADDR_MSG21XX, &bWriteData1, 1);
    return bReadData;
}


static void drvISP_ChipErase(void)
{
    u8 bWriteData[5] = { 0x00, 0x00, 0x00, 0x00, 0x00 };
    u8 bWriteData1 = 0x12;
		u32 timeOutCount=0;
    drvISP_WriteEnable();

    
    bWriteData[0] = 0x10;
    bWriteData[1] = 0x50;
    HalTscrCDevWriteI2CSeq(FW_UPDATE_ADDR_MSG21XX, bWriteData, 2);
    HalTscrCDevWriteI2CSeq(FW_UPDATE_ADDR_MSG21XX, &bWriteData1, 1);

    
    bWriteData[0] = 0x10;
    bWriteData[1] = 0x01;
    bWriteData[2] = 0x00;
    HalTscrCDevWriteI2CSeq(FW_UPDATE_ADDR_MSG21XX, bWriteData, 3);
    HalTscrCDevWriteI2CSeq(FW_UPDATE_ADDR_MSG21XX, &bWriteData1, 1);

    
    bWriteData[0] = 0x10;
    bWriteData[1] = 0x04;
    HalTscrCDevWriteI2CSeq(FW_UPDATE_ADDR_MSG21XX, bWriteData, 2);
    HalTscrCDevWriteI2CSeq(FW_UPDATE_ADDR_MSG21XX, &bWriteData1, 1);
		udelay(100);        
    timeOutCount=0;
		while ( ( drvISP_ReadStatus() & 0x01 ) == 0x01 )
		{
		   timeOutCount++;
	     if ( timeOutCount >= 100000 ) break; 
	  }
    drvISP_WriteEnable();

    bWriteData[0] = 0x10;
    bWriteData[1] = 0xC7;

  	HalTscrCDevWriteI2CSeq(FW_UPDATE_ADDR_MSG21XX, bWriteData, 2);
    HalTscrCDevWriteI2CSeq(FW_UPDATE_ADDR_MSG21XX, &bWriteData1, 1);
		udelay(100);        
		timeOutCount=0;
		while ( ( drvISP_ReadStatus() & 0x01 ) == 0x01 )
		{
		   timeOutCount++;
	     if ( timeOutCount >= 500000 ) break; 
	  }
}

static void drvISP_Program(u16 k, u8* pDataToWrite)
{
    u16 i = 0;
    u16 j = 0;
    
    u8 TX_data[133];
    u8 bWriteData1 = 0x12;
    u32 addr = k * 1024;
		u32 timeOutCount=0;
    for (j = 0; j < 8; j++)   
    {
        TX_data[0] = 0x10;
        TX_data[1] = 0x02;
        TX_data[2] = (addr + 128 * j) >> 16;
        TX_data[3] = (addr + 128 * j) >> 8;
        TX_data[4] = (addr + 128 * j);
        for (i = 0; i < 128; i++)
        {
            TX_data[5 + i] = pDataToWrite[j * 128 + i];
        }
        udelay(100);        
       
        timeOutCount=0;
				while ( ( drvISP_ReadStatus() & 0x01 ) == 0x01 )
				{
		   			timeOutCount++;
	     			if ( timeOutCount >= 100000 ) break; 
	  		}
        
        
        
        drvISP_WriteEnable();
        HalTscrCDevWriteI2CSeq(FW_UPDATE_ADDR_MSG21XX, TX_data, 133);   
        HalTscrCDevWriteI2CSeq(FW_UPDATE_ADDR_MSG21XX, &bWriteData1, 1);
    }
}


static void drvISP_Verify(u16 k, u8* pDataToVerify)
{
    u16 i = 0, j = 0;
    u8 bWriteData[5] =
    {
        0x10, 0x03, 0, 0, 0
    };
    u8 RX_data[256];
    u8 bWriteData1 = 0x12;
    u32 addr = k * 1024;
    u8 index=0;
    u32 timeOutCount;
    for (j = 0; j < 8; j++)   
    {
        bWriteData[2] = (u8)((addr + j * 128) >> 16);
        bWriteData[3] = (u8)((addr + j * 128) >> 8);
        bWriteData[4] = (u8)(addr + j * 128);
        udelay(100);        
        
        
        timeOutCount=0;
				while ( ( drvISP_ReadStatus() & 0x01 ) == 0x01 )
				{
		   		timeOutCount++;
	     		if ( timeOutCount >= 100000 ) break; 
	  		}
        
        
        
        HalTscrCDevWriteI2CSeq(FW_UPDATE_ADDR_MSG21XX, bWriteData, 5);    
        udelay(100);        
        drvISP_Read(128, RX_data);
        HalTscrCDevWriteI2CSeq(FW_UPDATE_ADDR_MSG21XX, &bWriteData1, 1);    
        for (i = 0; i < 128; i++)   
        {
	        if((RX_data[i]!=0)&&index<10)
			{
		        index++;
			}
            if (RX_data[i] != pDataToVerify[128 * j + i])
            {
                printk("k=%d,j=%d,i=%d===============Update Firmware Error================",k,j,i);
            }
        }
    }
}

static ssize_t firmware_update_show(struct device *dev,
                                    struct device_attribute *attr, char *buf)
{
    return sprintf(buf, "%s\n", fw_version);
}

static void _HalTscrHWReset(void)
{
	
	printk("<%s> msg21xx_rst_pin = %d, L%d.", __func__, msg21xx_rst_pin, __LINE__);
	
	gpio_direction_output(msg21xx_rst_pin, 1);
	gpio_set_value(msg21xx_rst_pin, 1);
	gpio_set_value(msg21xx_rst_pin, 0);
	mdelay(10);  
	gpio_set_value(msg21xx_rst_pin, 1);
	
	mdelay(50);
	
}

static ssize_t firmware_update_c2 ( struct device *dev,
                                    struct device_attribute *attr, const char *buf, size_t size )
{
    u8 i;
    u8 dbbus_tx_data[4];
    unsigned char dbbus_rx_data[2] = {0};

    
    dbbus_tx_data[0] = 0x10;
    dbbus_tx_data[1] = 0x11;
    dbbus_tx_data[2] = 0xE2;
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dbbus_tx_data, 3 );
    dbbus_rx_data[0] = 0;
    dbbus_rx_data[1] = 0;
    HalTscrCReadI2CSeq ( FW_ADDR_MSG21XX, &dbbus_rx_data[0], 2 );
    printk ( "dbbus_rx_data[0]=0x%x", dbbus_rx_data[0] );
    dbbus_tx_data[3] = dbbus_rx_data[0] & 0xF7;  
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dbbus_tx_data, 4 );

    
    dbbus_tx_data[0] = 0x10;
    dbbus_tx_data[1] = 0x1E;
    dbbus_tx_data[2] = 0x22;
    dbbus_tx_data[3] = 0x00;
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dbbus_tx_data, 4 );

    dbbus_tx_data[0] = 0x10;
    dbbus_tx_data[1] = 0x1E;
    dbbus_tx_data[2] = 0x23;
    dbbus_tx_data[3] = 0x00;
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dbbus_tx_data, 4 );

    
    dbbus_tx_data[0] = 0x10;
    dbbus_tx_data[1] = 0x08;
    dbbus_tx_data[2] = 0x0c;
    dbbus_tx_data[3] = 0x08;
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dbbus_tx_data, 4 );

    
    dbbus_tx_data[0] = 0x10;
    dbbus_tx_data[1] = 0x1E;
    dbbus_tx_data[2] = 0x02;
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dbbus_tx_data, 3 );
    HalTscrCReadI2CSeq ( FW_ADDR_MSG21XX, &dbbus_rx_data[0], 2 );
    printk ( "dbbus_rx_data[0]=0x%x", dbbus_rx_data[0] );
    dbbus_tx_data[3] = ( dbbus_rx_data[0] | 0x20 ); 
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dbbus_tx_data, 4 );

    
    dbbus_tx_data[0] = 0x10;
    dbbus_tx_data[1] = 0x1E;
    dbbus_tx_data[2] = 0x0E;
    dbbus_tx_data[3] = 0x02;
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dbbus_tx_data, 4 );

    
    dbbus_tx_data[0] = 0x10;
    dbbus_tx_data[1] = 0x1E;
    dbbus_tx_data[2] = 0x10;
    dbbus_tx_data[3] = 0x08;
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dbbus_tx_data, 4 );

    dbbusDWIICIICNotUseBus();
    dbbusDWIICNotStopMCU();
    dbbusDWIICExitSerialDebugMode();

    drvISP_EntryIspMode();
    drvISP_ChipErase();
    _HalTscrHWReset();
    mdelay ( 300 );

    
    dbbusDWIICEnterSerialDebugMode();
    dbbusDWIICStopMCU();
    dbbusDWIICIICUseBus();
    dbbusDWIICIICReshape();

    
    dbbus_tx_data[0] = 0x10;
    dbbus_tx_data[1] = 0x3C;
    dbbus_tx_data[2] = 0x60;
    dbbus_tx_data[3] = 0x55;
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dbbus_tx_data, 4 );
    dbbus_tx_data[0] = 0x10;
    dbbus_tx_data[1] = 0x3C;
    dbbus_tx_data[2] = 0x61;
    dbbus_tx_data[3] = 0xAA;
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dbbus_tx_data, 4 );

    
    dbbus_tx_data[0] = 0x10;
    dbbus_tx_data[1] = 0x0F;
    dbbus_tx_data[2] = 0xE6;
    dbbus_tx_data[3] = 0x01;
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dbbus_tx_data, 4 );

    
    dbbus_tx_data[0] = 0x10;
    dbbus_tx_data[1] = 0x11;
    dbbus_tx_data[2] = 0xE2;
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dbbus_tx_data, 3 );
    dbbus_rx_data[0] = 0;
    dbbus_rx_data[1] = 0;
    HalTscrCReadI2CSeq ( FW_ADDR_MSG21XX, &dbbus_rx_data[0], 2 );
    printk ( "dbbus_rx_data[0]=0x%x", dbbus_rx_data[0] );
    dbbus_tx_data[3] = dbbus_rx_data[0] & 0xF7;  
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dbbus_tx_data, 4 );

    
    dbbus_tx_data[0] = 0x10;
    dbbus_tx_data[1] = 0x1E;
    dbbus_tx_data[2] = 0x22;
    dbbus_tx_data[3] = 0x00;
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dbbus_tx_data, 4 );

    dbbus_tx_data[0] = 0x10;
    dbbus_tx_data[1] = 0x1E;
    dbbus_tx_data[2] = 0x23;
    dbbus_tx_data[3] = 0x00;
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dbbus_tx_data, 4 );

    
    dbbus_tx_data[0] = 0x10;
    dbbus_tx_data[1] = 0x08;
    dbbus_tx_data[2] = 0x0c;
    dbbus_tx_data[3] = 0x08;
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dbbus_tx_data, 4 );

    
    dbbus_tx_data[0] = 0x10;
    dbbus_tx_data[1] = 0x1E;
    dbbus_tx_data[2] = 0x02;
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dbbus_tx_data, 3 );
    HalTscrCReadI2CSeq ( FW_ADDR_MSG21XX, &dbbus_rx_data[0], 2 );
    printk ( "dbbus_rx_data[0]=0x%x", dbbus_rx_data[0] );
    dbbus_tx_data[3] = ( dbbus_rx_data[0] | 0x20 ); 
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dbbus_tx_data, 4 );

    
    dbbus_tx_data[0] = 0x10;
    dbbus_tx_data[1] = 0x1E;
    dbbus_tx_data[2] = 0x0E;
    dbbus_tx_data[3] = 0x02;
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dbbus_tx_data, 4 );

    
    dbbus_tx_data[0] = 0x10;
    dbbus_tx_data[1] = 0x1E;
    dbbus_tx_data[2] = 0x10;
    dbbus_tx_data[3] = 0x08;
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dbbus_tx_data, 4 );

    dbbusDWIICIICNotUseBus();
    dbbusDWIICNotStopMCU();
    dbbusDWIICExitSerialDebugMode();

    
    
    
    drvISP_EntryIspMode();

    for ( i = 0; i < 94; i++ ) 
    {
        drvISP_Program ( i, temp[i] ); 
        drvISP_Verify ( i, temp[i] ); 
    }
    printk ( "update OK\n" );
    drvISP_ExitIspMode();
	_HalTscrHWReset();
    FwDataCnt = 0;
    enable_irq(msg21xx_irq);
    return size;
}

static u32 Reflect ( u32 ref, char ch ) 
{
    u32 value = 0;
    u32 i = 0;

    for ( i = 1; i < ( ch + 1 ); i++ )
    {
        if ( ref & 1 )
        {
            value |= 1 << ( ch - i );
        }
        ref >>= 1;
    }
    return value;
}

u32 Get_CRC ( u32 text, u32 prevCRC, u32 *crc32_table )
{
    u32  ulCRC = prevCRC;
	ulCRC = ( ulCRC >> 8 ) ^ crc32_table[ ( ulCRC & 0xFF ) ^ text];
    return ulCRC ;
}
static void Init_CRC32_Table ( u32 *crc32_table )
{
    u32 magicnumber = 0x04c11db7;
    u32 i = 0, j;

    for ( i = 0; i <= 0xFF; i++ )
    {
        crc32_table[i] = Reflect ( i, 8 ) << 24;
        for ( j = 0; j < 8; j++ )
        {
            crc32_table[i] = ( crc32_table[i] << 1 ) ^ ( crc32_table[i] & ( 0x80000000L ) ? magicnumber : 0 );
        }
        crc32_table[i] = Reflect ( crc32_table[i], 32 );
    }
}

typedef enum
{
	EMEM_ALL = 0,
	EMEM_MAIN,
	EMEM_INFO,
} EMEM_TYPE_t;

static void drvDB_WriteReg8Bit ( u8 bank, u8 addr, u8 data )
{
    u8 tx_data[4] = {0x10, bank, addr, data};
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, tx_data, 4 );
}

static void drvDB_WriteReg ( u8 bank, u8 addr, u16 data )
{
    u8 tx_data[5] = {0x10, bank, addr, data & 0xFF, data >> 8};
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, tx_data, 5 );
}

static unsigned short drvDB_ReadReg ( u8 bank, u8 addr )
{
    u8 tx_data[3] = {0x10, bank, addr};
    u8 rx_data[2] = {0};

    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, tx_data, 3 );
    HalTscrCReadI2CSeq ( FW_ADDR_MSG21XX, &rx_data[0], 2 );
    return ( rx_data[1] << 8 | rx_data[0] );
}
static int drvTP_erase_emem_c32 ( void )
{
    
    
    
    
    
    drvDB_WriteReg ( 0x16, 0x1E, 0xBEAF );

    
    drvDB_WriteReg ( 0x16, 0x08, 0x0000 );
    drvDB_WriteReg8Bit ( 0x16, 0x0E, 0x10 );
    mdelay ( 10 ); 

    
    drvDB_WriteReg8Bit ( 0x16, 0x08, 0x04 );
    drvDB_WriteReg8Bit ( 0x16, 0x0E, 0x10 );
    mdelay ( 10 ); 

    
    drvDB_WriteReg8Bit ( 0x16, 0x09, 0x60 );
    drvDB_WriteReg8Bit ( 0x16, 0x0E, 0x10 );

    
    drvDB_WriteReg8Bit ( 0x16, 0x08, 0x44 );
    
    drvDB_WriteReg8Bit ( 0x16, 0x09, 0x68 );
    
    drvDB_WriteReg8Bit ( 0x16, 0x08, 0xC4 );
    
    drvDB_WriteReg8Bit ( 0x16, 0x08, 0xE4 );
    
    drvDB_WriteReg8Bit ( 0x16, 0x09, 0x6A );
    
    drvDB_WriteReg8Bit ( 0x16, 0x0E, 0x10 );

    return ( 1 );
}

static ssize_t firmware_update_c32 ( struct device *dev, struct device_attribute *attr,
                                     const char *buf, size_t size,  EMEM_TYPE_t emem_type )
{
    u8  dbbus_tx_data[4];
    u8  dbbus_rx_data[2] = {0};
      

    u32 i, j;
    u32 crc_main, crc_main_tp;
    u32 crc_info, crc_info_tp;
    u16 reg_data = 0;

    crc_main = 0xffffffff;
    crc_info = 0xffffffff;

#if 1
    
    
    
    drvTP_erase_emem_c32();
    mdelay ( 1000 ); 

    
    _HalTscrHWReset();
    
    dbbusDWIICEnterSerialDebugMode();
    dbbusDWIICStopMCU();
    dbbusDWIICIICUseBus();
    dbbusDWIICIICReshape();
    mdelay ( 300 );

    
    drvDB_WriteReg8Bit ( 0x3C, 0x60, 0x55 );
    drvDB_WriteReg8Bit ( 0x3C, 0x61, 0xAA );

    
    
    

    
    do
    {
        reg_data = drvDB_ReadReg ( 0x3C, 0xE4 );
    }
    while ( reg_data != 0x1C70 );


    drvDB_WriteReg ( 0x3C, 0xE4, 0xE38F );  

    
    do
    {
        reg_data = drvDB_ReadReg ( 0x3C, 0xE4 );
    }
    while ( reg_data != 0x2F43 );


    
    Init_CRC32_Table ( &crc_tab[0] );

    for ( i = 0; i < 33; i++ ) 
    {
        if ( i < 32 )   
        {
            if ( i == 31 )
            {
                temp[i][1014] = 0x5A; 
                temp[i][1015] = 0xA5; 

                for ( j = 0; j < 1016; j++ )
                {
                    
                    crc_main = Get_CRC ( temp[i][j], crc_main, &crc_tab[0] );
                }
            }
            else
            {
                for ( j = 0; j < 1024; j++ )
                {
                    
                    crc_main = Get_CRC ( temp[i][j], crc_main, &crc_tab[0] );
                }
            }
        }
        else  
        {
            for ( j = 0; j < 1024; j++ )
            {
                
                crc_info = Get_CRC ( temp[i][j], crc_info, &crc_tab[0] );
            }
        }

        
        for (j=0;j<128;j++)
			HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX_TP, &temp[i][j*8], 8);
        

        
        do
        {
            reg_data = drvDB_ReadReg ( 0x3C, 0xE4 );
        }
        while ( reg_data != 0xD0BC );
		printk( "reg_data1=0x%x\n", reg_data );
        drvDB_WriteReg ( 0x3C, 0xE4, 0x2F43 );
    }

    
    drvDB_WriteReg ( 0x3C, 0xE4, 0x1380 );

    mdelay ( 10 ); 
    
    do
    {
        reg_data = drvDB_ReadReg ( 0x3C, 0xE4 );
    }
    while ( reg_data != 0x9432 );
	printk( "reg_data2=0x%x\n", reg_data );
	
    crc_main = crc_main ^ 0xffffffff;
    crc_info = crc_info ^ 0xffffffff;

    
    crc_main_tp = drvDB_ReadReg ( 0x3C, 0x80 );
    crc_main_tp = ( crc_main_tp << 16 ) | drvDB_ReadReg ( 0x3C, 0x82 );
 
    
    crc_info_tp = drvDB_ReadReg ( 0x3C, 0xA0 );
    crc_info_tp = ( crc_info_tp << 16 ) | drvDB_ReadReg ( 0x3C, 0xA2 );

    printk( "crc_main=0x%x, crc_info=0x%x, crc_main_tp=0x%x, crc_info_tp=0x%x\n",
               crc_main, crc_info, crc_main_tp, crc_info_tp );

    
    if ( ( crc_main_tp != crc_main ) || ( crc_info_tp != crc_info ) )
    {
        printk ( "update FAILED\n" );
		_HalTscrHWReset();
        FwDataCnt = 0;
    	enable_irq(msg21xx_irq);		
        return ( 0 );
    }

    printk ( "update OK\n" );
	_HalTscrHWReset();
    FwDataCnt = 0;
	enable_irq(msg21xx_irq);

    return size;
#endif
}

static int drvTP_erase_emem_c33 ( EMEM_TYPE_t emem_type )
{
    
    drvDB_WriteReg ( 0x0F, 0xE6, 0x0001 );

    
    drvDB_WriteReg8Bit ( 0x3C, 0x60, 0x55 );
    drvDB_WriteReg8Bit ( 0x3C, 0x61, 0xAA );

    
    drvDB_WriteReg8Bit ( 0x16, 0x1A, 0xBA );
    drvDB_WriteReg8Bit ( 0x16, 0x1B, 0xAB );

    
    drvDB_WriteReg8Bit ( 0x16, 0x18, 0x80 );

    if ( emem_type == EMEM_ALL )
    {
        drvDB_WriteReg8Bit ( 0x16, 0x08, 0x10 ); 
    }

    drvDB_WriteReg8Bit ( 0x16, 0x18, 0x40 );
    mdelay ( 10 );

    drvDB_WriteReg8Bit ( 0x16, 0x18, 0x80 );

    
    if ( emem_type == EMEM_MAIN )
    {
        drvDB_WriteReg8Bit ( 0x16, 0x0E, 0x04 ); 
    }
    else
    {
        drvDB_WriteReg8Bit ( 0x16, 0x0E, 0x08 ); 
    }

    return ( 1 );
}

static int drvTP_read_emem_dbbus_c33 ( EMEM_TYPE_t emem_type, u16 addr, size_t size, u8 *p, size_t set_pce_high )
{
    u32 i;

    
    drvDB_WriteReg ( 0x16, 0x00, addr );

    
    drvDB_WriteReg ( 0x16, 0x0C, drvDB_ReadReg ( 0x16, 0x0C ) | 0x0001 );

    
    drvDB_WriteReg ( 0x16, 0x1A, 0xABBA );

    
    if ( emem_type == EMEM_INFO )
    {
        
        drvDB_WriteReg ( 0x16, 0x18, drvDB_ReadReg ( 0x16, 0x18 ) | 0x0080 );
        mdelay ( 10 );

        
        drvDB_WriteReg ( 0x16, 0x08, 0x0010 );
    }

    
    drvDB_WriteReg ( 0x16, 0x18, drvDB_ReadReg ( 0x16, 0x18 ) | 0x0040 );
    mdelay ( 10 );

    
    while ( ( drvDB_ReadReg ( 0x16, 0x10 ) & 0x0004 ) != 0x0004 );

    for ( i = 0; i < size; i += 4 )
    {
        
        drvDB_WriteReg ( 0x16, 0x0E, drvDB_ReadReg ( 0x16, 0x0E ) | 0x0001 );

        
        while ( ( drvDB_ReadReg ( 0x16, 0x10 ) & 0x0001 ) != 0x0001 );

        p[i + 0] = drvDB_ReadReg ( 0x16, 0x04 ) & 0xFF;
        p[i + 1] = ( drvDB_ReadReg ( 0x16, 0x04 ) >> 8 ) & 0xFF;
        p[i + 2] = drvDB_ReadReg ( 0x16, 0x06 ) & 0xFF;
        p[i + 3] = ( drvDB_ReadReg ( 0x16, 0x06 ) >> 8 ) & 0xFF;
    }

    
    drvDB_WriteReg ( 0x16, 0x0C, drvDB_ReadReg ( 0x16, 0x0C ) & ( ~0x0001 ) );

    
    drvDB_WriteReg ( 0x16, 0x00, 0x0000 );

    
    if ( emem_type == EMEM_INFO )
    {
        
        drvDB_WriteReg ( 0x16, 0x18, drvDB_ReadReg ( 0x16, 0x18 ) | 0x0080 );
        mdelay ( 10 );
        
        drvDB_WriteReg ( 0x16, 0x08, drvDB_ReadReg ( 0x16, 0x08 ) & ( ~0x0010 ) );

        drvDB_WriteReg ( 0x16, 0x18, drvDB_ReadReg ( 0x16, 0x18 ) | 0x0040 );
        while ( ( drvDB_ReadReg ( 0x16, 0x10 ) & 0x0004 ) != 0x0004 );
    }

    
    drvDB_WriteReg ( 0x16, 0x1A, 0x0000 );

    if ( set_pce_high )
    {
        
        drvDB_WriteReg ( 0x16, 0x18, drvDB_ReadReg ( 0x16, 0x18 ) | 0x0040 );
        while ( ( drvDB_ReadReg ( 0x16, 0x10 ) & 0x0004 ) != 0x0004 );
    }

    return ( 1 );
}

static int drvTP_read_info_dwiic_c33 ( void )
{
    u8  dwiic_tx_data[5];
    u8  dwiic_rx_data[4];
    u16 reg_data=0;
    mdelay ( 300 );

    
    drvDB_WriteReg8Bit ( 0x3C, 0x60, 0x55 );
    drvDB_WriteReg8Bit ( 0x3C, 0x61, 0xAA );

    drvDB_WriteReg ( 0x3C, 0xE4, 0xA4AB );

	drvDB_WriteReg ( 0x1E, 0x04, 0x7d60 );

    
    drvDB_WriteReg ( 0x1E, 0x04, 0x829F );
	mdelay ( 1 );
    dwiic_tx_data[0] = 0x10;
    dwiic_tx_data[1] = 0x0F;
    dwiic_tx_data[2] = 0xE6;
    dwiic_tx_data[3] = 0x00;
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dwiic_tx_data, 4 );	
    mdelay ( 100 );

    do{
        reg_data = drvDB_ReadReg ( 0x3C, 0xE4 );
    }
    while ( reg_data != 0x5B58 );

    dwiic_tx_data[0] = 0x72;
    dwiic_tx_data[1] = 0x80;
    dwiic_tx_data[2] = 0x00;
    dwiic_tx_data[3] = 0x04;
    dwiic_tx_data[4] = 0x00;
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX_TP , dwiic_tx_data, 5 );

    mdelay ( 300 );

    
    HalTscrCReadI2CSeq ( FW_ADDR_MSG21XX_TP, &temp[34][0], 1024 );
	mdelay ( 1000 );
	{
		int iii = 0;
		printk("<%s>: temp[34][0..10] = .\n", __func__);
		for (iii = 0; iii< 10 ; iii++)
			printk("0x%x,\n", temp[34][iii]);
		printk(" L%d.\n", __LINE__);
    }
    return ( 1 );
}

static int drvTP_info_updata_C33 ( u16 start_index, u8 *data, u16 size )
{
    
    u16 i;
    for ( i = 0; i < size; i++ )
    {
        temp[34][start_index] = * ( data + i );
        start_index++;
    }
    return ( 1 );
}

static ssize_t firmware_update_c33 ( struct device *dev, struct device_attribute *attr,
                                     const char *buf, size_t size, EMEM_TYPE_t emem_type )
{
    u8  dbbus_tx_data[4];
    u8  dbbus_rx_data[2] = {0};
    u8  life_counter[2];
    u32 i, j;
    u32 crc_main, crc_main_tp;
    u32 crc_info, crc_info_tp;
  
    int update_pass = 1;
    u16 reg_data = 0;

    crc_main = 0xffffffff;
    crc_info = 0xffffffff;

    drvTP_read_info_dwiic_c33();
	
    if ( temp[34][0] == 'M' && temp[34][1] == 'S' && temp[34][2] == 'T' && temp[34][3] == 'A' && temp[34][4] == 'R' && temp[34][5] == 'T' && temp[34][6] == 'P' && temp[34][7] == 'C' )
    {
        
        

		temp[34][8]=temp[32][8];
		temp[34][9]=temp[32][9];
		temp[34][10]=temp[32][10];
		temp[34][11]=temp[32][11];
        
        life_counter[1] = (( ( (temp[34][13] << 8 ) | temp[34][12]) + 1 ) >> 8 ) & 0xFF;
        life_counter[0] = ( ( (temp[34][13] << 8 ) | temp[34][12]) + 1 ) & 0xFF;
		temp[34][12]=life_counter[0];
		temp[34][13]=life_counter[1];
        
        drvDB_WriteReg ( 0x3C, 0xE4, 0x78C5 );
		drvDB_WriteReg ( 0x1E, 0x04, 0x7d60 );
        
        drvDB_WriteReg ( 0x1E, 0x04, 0x829F );

        mdelay ( 50 );

        
        do
        {
            reg_data = drvDB_ReadReg ( 0x3C, 0xE4 );

        }
        while ( reg_data != 0x2F43 );

        
        HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX_TP , &temp[34][0], 1024 );

        
        do
        {
            reg_data = drvDB_ReadReg ( 0x3C, 0xE4 );
        }
        while ( reg_data != 0xD0BC );
		{
    	}
    }
    

    drvTP_erase_emem_c33 ( EMEM_MAIN );
	mdelay ( 1000 );

    
    _HalTscrHWReset();
	
    
    dbbusDWIICEnterSerialDebugMode();
    dbbusDWIICStopMCU();
    dbbusDWIICIICUseBus();
    dbbusDWIICIICReshape();
    mdelay ( 300 );

    
    
    

    
    if ( ( emem_type == EMEM_ALL ) || ( emem_type == EMEM_MAIN ) )
    {
        do
        {
            reg_data = drvDB_ReadReg ( 0x3C, 0xE4 );
        }
        while ( reg_data != 0x1C70 );
    }

    switch ( emem_type )
    {
        case EMEM_ALL:
            drvDB_WriteReg ( 0x3C, 0xE4, 0xE38F );  
            break;
        case EMEM_MAIN:
            drvDB_WriteReg ( 0x3C, 0xE4, 0x7731 );  
            break;
        case EMEM_INFO:
            drvDB_WriteReg ( 0x3C, 0xE4, 0x7731 );  

            drvDB_WriteReg8Bit ( 0x0F, 0xE6, 0x01 );

            drvDB_WriteReg8Bit ( 0x3C, 0xE4, 0xC5 ); 
            drvDB_WriteReg8Bit ( 0x3C, 0xE5, 0x78 ); 

            drvDB_WriteReg8Bit ( 0x1E, 0x04, 0x9F );
            drvDB_WriteReg8Bit ( 0x1E, 0x05, 0x82 );

            drvDB_WriteReg8Bit ( 0x0F, 0xE6, 0x00 );
            mdelay ( 100 );
            break;
    }

    
    do
    {
        reg_data = drvDB_ReadReg ( 0x3C, 0xE4 );
    }
    while ( reg_data != 0x2F43 );

    
    Init_CRC32_Table ( &crc_tab[0] );

    for ( i = 0; i < 33; i++ ) 
    {
        if ( emem_type == EMEM_INFO )
			i = 32;

        if ( i < 32 )   
        {
            if ( i == 31 )
            {
                temp[i][1014] = 0x5A; 
                temp[i][1015] = 0xA5; 

                for ( j = 0; j < 1016; j++ )
                {
                    
                    crc_main = Get_CRC ( temp[i][j], crc_main, &crc_tab[0] );
                }
            }
            else
            {
                for ( j = 0; j < 1024; j++ )
                {
                    
                    crc_main = Get_CRC ( temp[i][j], crc_main, &crc_tab[0] );
                }
            }
        }
        else  
        {
            for ( j = 0; j < 1024; j++ )
            {
                
                crc_info = Get_CRC ( temp[i][j], crc_info, &crc_tab[0] );
            }
            if ( emem_type == EMEM_MAIN ) break;
        }

        
        HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX_TP, temp[i], 1024 );
		{
    	}
        
        do
        {
            reg_data = drvDB_ReadReg ( 0x3C, 0xE4 );
        }
        while ( reg_data != 0xD0BC );
		
		printk("<%s> i = %d, L%d.", __func__, i, __LINE__);
        drvDB_WriteReg ( 0x3C, 0xE4, 0x2F43 );
		printk("<%s> i = %d, L%d.", __func__, i, __LINE__);
    }

    if ( ( emem_type == EMEM_ALL ) || ( emem_type == EMEM_MAIN ) )
    {
        
        drvDB_WriteReg ( 0x3C, 0xE4, 0x1380 );

    }
    mdelay ( 10 ); 

    if ( ( emem_type == EMEM_ALL ) || ( emem_type == EMEM_MAIN ) )
    {
        
        do
        {
            reg_data = drvDB_ReadReg ( 0x3C, 0xE4 );
        }while ( reg_data != 0x9432 );

    }

    crc_main = crc_main ^ 0xffffffff;
    crc_info = crc_info ^ 0xffffffff;

    if ( ( emem_type == EMEM_ALL ) || ( emem_type == EMEM_MAIN ) )
    {
        
        crc_main_tp = drvDB_ReadReg ( 0x3C, 0x80 );
        crc_main_tp = ( crc_main_tp << 16 ) | drvDB_ReadReg ( 0x3C, 0x82 );

        
        crc_info_tp = drvDB_ReadReg ( 0x3C, 0xA0 );
        crc_info_tp = ( crc_info_tp << 16 ) | drvDB_ReadReg ( 0x3C, 0xA2 );

    }
    printk ( "crc_main=0x%x, crc_info=0x%x, crc_main_tp=0x%x, crc_info_tp=0x%x\n",
               crc_main, crc_info, crc_main_tp, crc_info_tp );

    

    update_pass = 1;
	if ( ( emem_type == EMEM_ALL ) || ( emem_type == EMEM_MAIN ) )
    {
        if ( crc_main_tp != crc_main )
            update_pass = 0;

        if ( crc_info_tp != crc_info )
            update_pass = 0;
    }

    if ( !update_pass )
    {
        printk ( "update FAILED\n" );
		_HalTscrHWReset();
        FwDataCnt = 0;
    	enable_irq(msg21xx_irq);
        return ( 0 );
    }

    printk ( "update OK\n" );
	_HalTscrHWReset();
    FwDataCnt = 0;
    enable_irq(msg21xx_irq);
    return size;
}

#define _FW_UPDATE_C3_
#ifdef _FW_UPDATE_C3_
static ssize_t firmware_update_store ( struct device *dev,
                                       struct device_attribute *attr, const char *buf, size_t size )
{
    u8 i;
    u8 dbbus_tx_data[4];
    unsigned char dbbus_rx_data[2] = {0};
	disable_irq(msg21xx_irq);

    _HalTscrHWReset();

    
    dbbusDWIICEnterSerialDebugMode();
    dbbusDWIICStopMCU();
    dbbusDWIICIICUseBus();
    dbbusDWIICIICReshape();
    mdelay ( 300 );

    
    dbbus_tx_data[0] = 0x10;
    dbbus_tx_data[1] = 0x3C;
    dbbus_tx_data[2] = 0x60;
    dbbus_tx_data[3] = 0x55;
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dbbus_tx_data, 4 );
    dbbus_tx_data[0] = 0x10;
    dbbus_tx_data[1] = 0x3C;
    dbbus_tx_data[2] = 0x61;
    dbbus_tx_data[3] = 0xAA;
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dbbus_tx_data, 4 );
    
    dbbus_tx_data[0] = 0x10;
    dbbus_tx_data[1] = 0x0F;
    dbbus_tx_data[2] = 0xE6;
    dbbus_tx_data[3] = 0x01;
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dbbus_tx_data, 4 );
    
    
    
	
    
    dbbus_tx_data[0] = 0x10;
    dbbus_tx_data[1] = 0x1E;
    dbbus_tx_data[2] = 0xCC;
    HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dbbus_tx_data, 3 );
    HalTscrCReadI2CSeq ( FW_ADDR_MSG21XX, &dbbus_rx_data[0], 2 );
    if ( dbbus_rx_data[0] == 2 )
    {
        
        dbbus_tx_data[0] = 0x10;
        dbbus_tx_data[1] = 0x3C;
        dbbus_tx_data[2] = 0xEA;
        HalTscrCDevWriteI2CSeq ( FW_ADDR_MSG21XX, dbbus_tx_data, 3 );
        HalTscrCReadI2CSeq ( FW_ADDR_MSG21XX, &dbbus_rx_data[0], 2 );
        printk ( "dbbus_rx version[0]=0x%x", dbbus_rx_data[0] );

        if (0){
            return firmware_update_c33 ( dev, attr, buf, size, EMEM_MAIN );
		}
        else
		{

            return firmware_update_c32 ( dev, attr, buf, size, EMEM_ALL );
        }
    }
    else
    {
        return firmware_update_c2 ( dev, attr, buf, size );
    } 
}
#else

static ssize_t firmware_update_store(struct device *dev,
                                     struct device_attribute *attr, const char *buf, size_t size)
{
    u8 i;
    u8 dbbus_tx_data[4];
    unsigned char dbbus_rx_data[2] = {0};


		_HalTscrHWReset();
		
		  dbbusDWIICEnterSerialDebugMode();
		dbbusDWIICStopMCU();
		dbbusDWIICIICUseBus();
		dbbusDWIICIICReshape();
		mdelay(300);
		
				
		
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x3C;
		dbbus_tx_data[2] = 0x60;
		dbbus_tx_data[3] = 0x55;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x3C;
		dbbus_tx_data[2] = 0x61;
		dbbus_tx_data[3] = 0xAA;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);

	  
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x0F;
		dbbus_tx_data[2] = 0xE6;
		dbbus_tx_data[3] = 0x01;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);


	  
    dbbus_tx_data[0] = 0x10;
    dbbus_tx_data[1] = 0x11;
    dbbus_tx_data[2] = 0xE2;
    HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 3);
    dbbus_rx_data[0] = 0;
    dbbus_rx_data[1] = 0;
    HalTscrCReadI2CSeq(FW_ADDR_MSG21XX, &dbbus_rx_data[0], 2);
    printk("dbbus_rx_data[0]=0x%x", dbbus_rx_data[0]);
    dbbus_tx_data[3] = dbbus_rx_data[0] & 0xF7;  
    HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);



		
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x1E;
		dbbus_tx_data[2] = 0x22;
		dbbus_tx_data[2] = 0x00;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);
		
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x1E;
		dbbus_tx_data[2] = 0x23;
		dbbus_tx_data[2] = 0x00;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);

		
	  
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x08;
		dbbus_tx_data[2] = 0x0c;
		dbbus_tx_data[3] = 0x08;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);

	  
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x1E;
		dbbus_tx_data[2] = 0x02;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 3);
		HalTscrCReadI2CSeq(FW_ADDR_MSG21XX, &dbbus_rx_data[0], 2);
		printk("dbbus_rx_data[0]=0x%x", dbbus_rx_data[0]);
		dbbus_tx_data[3] = (dbbus_rx_data[0] | 0x20);  
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);


	  
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x1E;
		dbbus_tx_data[2] = 0x0E;
		dbbus_tx_data[3] = 0x02;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);


	  
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x1E;
		dbbus_tx_data[2] = 0x10;
		dbbus_tx_data[3] = 0x08;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);

		dbbusDWIICIICNotUseBus();
		dbbusDWIICNotStopMCU();
		dbbusDWIICExitSerialDebugMode();
		
		
		
    drvISP_EntryIspMode();
    drvISP_ChipErase();
    _HalTscrHWReset();
    mdelay(300);
    
    
    dbbusDWIICEnterSerialDebugMode();
		dbbusDWIICStopMCU();
		dbbusDWIICIICUseBus();
		dbbusDWIICIICReshape();


		
		
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x3C;
		dbbus_tx_data[2] = 0x60;
		dbbus_tx_data[3] = 0x55;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x3C;
		dbbus_tx_data[2] = 0x61;
		dbbus_tx_data[3] = 0xAA;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);

	  
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x0F;
		dbbus_tx_data[2] = 0xE6;
		dbbus_tx_data[3] = 0x01;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);


	  
    dbbus_tx_data[0] = 0x10;
    dbbus_tx_data[1] = 0x11;
    dbbus_tx_data[2] = 0xE2;
    HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 3);
    dbbus_rx_data[0] = 0;
    dbbus_rx_data[1] = 0;
    HalTscrCReadI2CSeq(FW_ADDR_MSG21XX, &dbbus_rx_data[0], 2);
    printk("dbbus_rx_data[0]=0x%x", dbbus_rx_data[0]);
    dbbus_tx_data[3] = dbbus_rx_data[0] & 0xF7;  
    HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);



		
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x1E;
		dbbus_tx_data[2] = 0x22;
		dbbus_tx_data[2] = 0x00;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);
		
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x1E;
		dbbus_tx_data[2] = 0x23;
		dbbus_tx_data[2] = 0x00;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);

	  
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x08;
		dbbus_tx_data[2] = 0x0c;
		dbbus_tx_data[3] = 0x08;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);
		
	  
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x1E;
		dbbus_tx_data[2] = 0x02;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 3);
		HalTscrCReadI2CSeq(FW_ADDR_MSG21XX, &dbbus_rx_data[0], 2);
		printk("dbbus_rx_data[0]=0x%x", dbbus_rx_data[0]);
		dbbus_tx_data[3] = (dbbus_rx_data[0] | 0x20);  
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);


	  
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x1E;
		dbbus_tx_data[2] = 0x0E;
		dbbus_tx_data[3] = 0x02;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);


	  
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x1E;
		dbbus_tx_data[2] = 0x10;
		dbbus_tx_data[3] = 0x08;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);

		dbbusDWIICIICNotUseBus();
		dbbusDWIICNotStopMCU();
		dbbusDWIICExitSerialDebugMode();

    
    
    
    drvISP_EntryIspMode();

    for (i = 0; i < 94; i++)   
    {
        drvISP_Program(i, temp[i]);    
        drvISP_Verify ( i, temp[i] ); 
    }
		printk("update OK\n");
    drvISP_ExitIspMode();
    FwDataCnt = 0;
    return size;
}
#endif

static DEVICE_ATTR(update, CTP_AUTHORITY, firmware_update_show, firmware_update_store);


static ssize_t firmware_clear_show(struct device *dev,
                                    struct device_attribute *attr, char *buf)
{
    u16 k=0,i = 0, j = 0;
    u8 bWriteData[5] =
    {
        0x10, 0x03, 0, 0, 0
    };
    u8 RX_data[256];
    u8 bWriteData1 = 0x12;
	u32 addr = 0;
		u32 timeOutCount=0;
	for (k = 0; k < 94; i++)   
   {
      addr = k * 1024;
    for (j = 0; j < 8; j++)   
    {
        bWriteData[2] = (u8)((addr + j * 128) >> 16);
        bWriteData[3] = (u8)((addr + j * 128) >> 8);
        bWriteData[4] = (u8)(addr + j * 128);
        udelay(100);        

        timeOutCount=0;
				while ( ( drvISP_ReadStatus() & 0x01 ) == 0x01 )
				{
		   		timeOutCount++;
	     		if ( timeOutCount >= 100000 ) break; 
	  		}
        
        
        HalTscrCDevWriteI2CSeq(FW_UPDATE_ADDR_MSG21XX, bWriteData, 5);    
        udelay(100);        
        drvISP_Read(128, RX_data);
        HalTscrCDevWriteI2CSeq(FW_UPDATE_ADDR_MSG21XX, &bWriteData1, 1);    
        for (i = 0; i < 128; i++)   
        {
            if (RX_data[i] != 0xFF)
            {
                printk("k=%d,j=%d,i=%d===============erase not clean================",k,j,i);
            }
        }
    }
	}
   printk("read finish\n");
    return sprintf(buf, "%s\n", fw_version);
}

static ssize_t firmware_clear_store(struct device *dev,
                                     struct device_attribute *attr, const char *buf, size_t size)
{

		u8 dbbus_tx_data[4];
		unsigned char dbbus_rx_data[2] = {0};

		_HalTscrHWReset();
		dbbusDWIICEnterSerialDebugMode();
		dbbusDWIICStopMCU();
		dbbusDWIICIICUseBus();
		dbbusDWIICIICReshape();


		
		
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x3C;
		dbbus_tx_data[2] = 0x60;
		dbbus_tx_data[3] = 0x55;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x3C;
		dbbus_tx_data[2] = 0x61;
		dbbus_tx_data[3] = 0xAA;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);

	  
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x0F;
		dbbus_tx_data[2] = 0xE6;
		dbbus_tx_data[3] = 0x01;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);


	  
    dbbus_tx_data[0] = 0x10;
    dbbus_tx_data[1] = 0x11;
    dbbus_tx_data[2] = 0xE2;
    HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 3);
    dbbus_rx_data[0] = 0;
    dbbus_rx_data[1] = 0;
    HalTscrCReadI2CSeq(FW_ADDR_MSG21XX, &dbbus_rx_data[0], 2);
    printk("dbbus_rx_data[0]=0x%x", dbbus_rx_data[0]);
    dbbus_tx_data[3] = dbbus_rx_data[0] & 0xF7;  
    HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);



		
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x1E;
		dbbus_tx_data[2] = 0x22;
		dbbus_tx_data[2] = 0x00;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);
		
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x1E;
		dbbus_tx_data[2] = 0x23;
		dbbus_tx_data[2] = 0x00;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);

		
	  
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x08;
		dbbus_tx_data[2] = 0x0c;
		dbbus_tx_data[3] = 0x08;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);
	  
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x1E;
		dbbus_tx_data[2] = 0x02;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 3);
		HalTscrCReadI2CSeq(FW_ADDR_MSG21XX, &dbbus_rx_data[0], 2);
		printk("dbbus_rx_data[0]=0x%x", dbbus_rx_data[0]);
		dbbus_tx_data[3] = (dbbus_rx_data[0] | 0x20);  
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);


	  
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x1E;
		dbbus_tx_data[2] = 0x0E;
		dbbus_tx_data[3] = 0x02;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);


	  
		dbbus_tx_data[0] = 0x10;
		dbbus_tx_data[1] = 0x1E;
		dbbus_tx_data[2] = 0x10;
		dbbus_tx_data[3] = 0x08;
		HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);

		dbbusDWIICIICNotUseBus();
		dbbusDWIICNotStopMCU();
		dbbusDWIICExitSerialDebugMode();


    
    
    
    drvISP_EntryIspMode();
	  printk("chip erase+\n");
    drvISP_ChipErase();
	  printk("chip erase-\n");
    drvISP_ExitIspMode();
    return size;
}

static DEVICE_ATTR(clear, CTP_AUTHORITY, firmware_clear_show, firmware_clear_store);


static ssize_t firmware_version_show(struct device *dev,
                                     struct device_attribute *attr, char *buf)
{

    printk("*** firmware_version_show fw_version = %s***\n", fw_version);
    return sprintf(buf, "%s\n", fw_version);

}

static ssize_t firmware_version_store(struct device *dev,
                                      struct device_attribute *attr, const char *buf, size_t size)
{
    unsigned char dbbus_tx_data[3];
    unsigned char dbbus_rx_data[4] ;
    

    fw_version = kzalloc(sizeof(char), GFP_KERNEL);

    dbbus_tx_data[0] = 0x53;
	dbbus_tx_data[1] = 0x00;
	dbbus_tx_data[2] = 0x74;

	
    
    HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX_TP, &dbbus_tx_data[0], 3);
    HalTscrCReadI2CSeq(FW_ADDR_MSG21XX_TP, &dbbus_rx_data[0], 4);

	major_version = (dbbus_rx_data[1]<<8)+dbbus_rx_data[0];
    minor_version= (dbbus_rx_data[3]<<8)+dbbus_rx_data[2];

    printk("***major = %d ***\n", major_version);
    printk("***minor = %d ***\n", minor_version);
    size=sprintf(fw_version,"%03d.%03d\n", major_version, minor_version);
	
    printk("***fw_version = %s ***\n", fw_version);


    return size;
}
static DEVICE_ATTR(version, CTP_AUTHORITY, firmware_version_show, firmware_version_store);

static ssize_t firmware_id_show(struct device *dev,
                                     struct device_attribute *attr, char *buf)
{
    unsigned char dbbus_tx_data[3];
    unsigned char dbbus_rx_data[4] ;
	int ret;
    

    dbbus_tx_data[0] = 0x53;
    dbbus_tx_data[1] = 0x00;
    dbbus_tx_data[2] = 0x74;

	

    HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX_TP, &dbbus_tx_data[0], 3);
    HalTscrCReadI2CSeq(FW_ADDR_MSG21XX_TP, &dbbus_rx_data[0], 4);

	major_version = (dbbus_rx_data[1]<<8)+dbbus_rx_data[0];
    minor_version= (dbbus_rx_data[3]<<8)+dbbus_rx_data[2];

    printk("***major = %d ***\n", major_version);
    printk("***minor = %d ***\n", minor_version);
    ret=sprintf(buf,"%03d.%03d\n", major_version, minor_version);
	return ret;
}

static DEVICE_ATTR(firmware_id, CTP_AUTHORITY, firmware_id_show, NULL);
static int fts_GetFWVer(unsigned long * pu32)
{
	unsigned char dbbus_tx_data[3];
    unsigned char dbbus_rx_data[4] ;
   
		
    dbbus_tx_data[0] = 0x53;
    dbbus_tx_data[1] = 0x00;
    dbbus_tx_data[2] = 0x74;
    HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX_TP, &dbbus_tx_data[0], 3);
    HalTscrCReadI2CSeq(FW_ADDR_MSG21XX_TP, &dbbus_rx_data[0], 4);

    major_version= (dbbus_rx_data[1]<<8)+dbbus_rx_data[0];
    minor_version= (dbbus_rx_data[3]<<8)+dbbus_rx_data[2];

   *pu32 = (major_version<<16) | minor_version;
   
    return 0;
}

static ssize_t firmware_data_show(struct device *dev,
                                  struct device_attribute *attr, char *buf)
{
    return FwDataCnt;
}

static ssize_t firmware_data_store(struct device *dev,
                                   struct device_attribute *attr, const char *buf, size_t size)
{

    int i,j;
	int counter_size = size / 1024;
	
    for (i = 0; i < counter_size; i++)
    {
        memcpy(temp[FwDataCnt], buf+(i*1024), 1024);
		for (j=0; j<10; j++) {
			printk("**temp[%d] = 0x%x.", j, temp[FwDataCnt][j]);
		}
		FwDataCnt++;
	}	
    printk("***FwDataCnt = %d ***\n", FwDataCnt);	
    return size;
}
static DEVICE_ATTR(data, CTP_AUTHORITY, firmware_data_show, firmware_data_store);




static ssize_t ty_touch_virtual_keys_show(struct kobject *kobj,
										  struct kobj_attribute *attr, char *buf)
{
		return sprintf(buf, 				   
				   __stringify(EV_KEY) ":" __stringify(KEY_MENU) ":110:880:60:60"
			   ":" __stringify(EV_KEY) ":" __stringify(KEY_HOMEPAGE) ":220:880:60:60"
			   ":" __stringify(EV_KEY) ":" __stringify(KEY_BACK) ":330:880:60:60"
			   "\n");	
}

static struct kobj_attribute ty_touch_virtual_keys_attr = {
	.attr = {
		.name = "virtualkeys.msg2133_ts",
		.mode = S_IRUGO,
	},
	.show = &ty_touch_virtual_keys_show,
};


static struct attribute *ty_touch_properties_attrs[] = {
	&ty_touch_virtual_keys_attr.attr,
	NULL
};

static struct attribute_group ty_touch_properties_attr_group = {
	.attrs = ty_touch_properties_attrs,
};


static int fts_creat_virtual_key_sysfs(void)
{
	struct kobject *properties_kobj;
	int ret = 0;

	properties_kobj = kobject_create_and_add("board_properties", NULL);
	if (properties_kobj)
		ret = sysfs_create_group(properties_kobj,
								 &ty_touch_properties_attr_group);
	if (!properties_kobj || ret)
		printk("failed to create board_properties\n");

	return ret;
}





static void msg21xx_suspend(struct early_suspend *h)
{
	printk(KERN_WARNING "Enter %s \n",__func__); 
	printk( "huanggq000, Enter %s \n",__func__); 
	
#if defined(__MSTAR_CTP_PS_ENABLE__)
	if(mstar2133_pls_opened)
	{
		printk("huanggq, ==%s== mstar2133_pls_opened ! return \n", __func__);
		return;
	}
#endif	

	if((msg21xx_irq)&&(test_and_clear_bit(0,&mstar_tp_status.irqen)))                
		disable_irq_nosync(msg21xx_irq);
		
	cancel_work_sync(&msg21xx_wq);    
        printk("msg21xx_suspend set reset pin \n");
	gpio_direction_output(msg21xx_i2c_client->platform_data->reset_gpio_number, 0);
	gpio_set_value(msg21xx_i2c_client->platform_data->reset_gpio_number, 0);      
       printk("msg21xx_suspend set reset pin ok \n");
}

static int mstar2133_pls_enable(void);
static void msg21xx_resume(struct early_suspend *h)
{
	printk( "huanggq000, Enter %s \n",__func__); 
	
	printk("Enter %s \n",__func__);
	
	
#if defined(__MSTAR_CTP_PS_ENABLE__)
	
	
	if(mstar2133_pls_opened && mstar2133_pls_enable_is_ok == 1)
	
	{
		printk("huanggq, ==%s= mstar2133_pls_opened ! return\n", __func__);
		return;
	}
#endif	

	gpio_direction_output(msg21xx_i2c_client->platform_data->reset_gpio_number, 1); 
	msleep(5);
	gpio_set_value(msg21xx_i2c_client->platform_data->reset_gpio_number, 1);
	msleep(5);
	
    if((msg21xx_irq)&&(!test_and_set_bit(0,&mstar_tp_status.irqen)))
		enable_irq(msg21xx_irq);

	#ifdef TP_PROXIMITY_SENSOR
	#endif

#if defined(__MSTAR_CTP_PS_ENABLE__)
	if(mstar2133_pls_opened && mstar2133_pls_enable_is_ok == 0)
	{
		msleep(200);
		mstar2133_pls_enable();
		printk("huanggq, ==%s= mstar2133_pls_opened ! again call mstar2133_pls_enable()\n", __func__);
	}
#endif		
}



static u8 Calculate_8BitsChecksum( u8 *msg, s32 s32Length )
{
    s32 s32Checksum = 0;
    s32 i;

    for ( i = 0 ; i < s32Length; i++ )
    {
        s32Checksum += msg[i];
    }

    return (u8)( ( -s32Checksum ) & 0xFF );
}




static void msg21xx_data_disposal(struct work_struct *work)
{
	int tempx;
	int tempy;

    u8 val[8] = {0};
    u8 Checksum = 0;
	u8 i; 
    u32 delta_x = 0, delta_y = 0;
    u32 u32X = 0;
    u32 u32Y = 0;
	u8 touchkeycode = 0;
	TouchScreenInfo_t *touchData;
	static u32 preKeyStatus=0;
    u32   result = 0;


	touchData = kzalloc(sizeof(TouchScreenInfo_t), GFP_KERNEL);
    memset(touchData, 0, sizeof(TouchScreenInfo_t));
    
    
    MSG21XX_PRINT("msg21xx_data_disposalmsg21xx_data_disposal  val=0x%x,  &val[0] = 0x%x ,device addr = 0x%x\n", val[0], &val[0], msg21xx_i2c_client->client->addr);
    result = i2c_master_recv(msg21xx_i2c_client->client,&val[0],REPORT_PACKET_LENGTH);
    MSG21XX_PRINT("msg21xx_data_disposalmsg21xx_data_disposal  result, %d \n", result);
    Checksum = Calculate_8BitsChecksum(&val[0], 7); 

	
    MSG21XX_PRINT("primary: val[0]=%d,val[1]=%d,val[2]=%d,val[3]=%d,val[4]=%d,val[5]=%d,val[6]=%d,val[7]=%d\n", val[0],val[1],val[2],val[3],val[4],val[5],val[6],val[7]);
    if ((Checksum == val[7]) && (val[0] == 0x52))   
    {
        u32X = (((val[1] & 0xF0) << 4) | val[2]);         
        u32Y = (((val[1] & 0x0F) << 8) | val[3]);

        delta_x = (((val[4] & 0xF0) << 4) | val[5]);
        delta_y = (((val[4] & 0x0F) << 8) | val[6]);
{
}
    	MSG21XX_PRINT("primary:: u32X=%d,u32Y=%d.\n",u32X,u32Y);

        
        

        if ((val[1] == 0xFF) && (val[2] == 0xFF) && (val[3] == 0xFF) && (val[4] == 0xFF) && (val[6] == 0xFF))
        {
            touchData->Point[0].X = 0; 
            touchData->Point[0].Y = 0; 


	    if((val[5]==0x0)||(val[5]==0xFF))
            {
                touchData->nFingerNum = 0; 
                touchData->nTouchKeyCode = 0; 
                touchData->nTouchKeyMode = 0; 
            }
            else
            {
            
#if defined(__MSTAR_CTP_PS_ENABLE__)
				if(0x80 == val[5]){	
					ps_state = 0;
					goto irq_enable;
				}
				else if (0x40 == val[5]){	
					ps_state = 1;
					goto irq_enable;
				} 
#endif	
                touchData->nTouchKeyMode = 1; 
                touchData->nTouchKeyCode = val[5]; 
                touchData->nFingerNum = 1;
		  MSG21XX_PRINT("useful key code report touch key code = %d.\n",touchData->nTouchKeyCode);		
            }

		  
        }
		else
		{
		    touchData->nTouchKeyMode = 0; 

			if ((delta_x == 0) && (delta_y == 0))
			{
				touchData->nFingerNum = 1; 
				
				
				touchData->Point[0].X =((u32X * MS_TS_MSG21XX_X_MAX) / 2048);
				touchData->Point[0].Y = ((u32Y * MS_TS_MSG21XX_Y_MAX ) / 2048);	

				
			}
			else
			{
				u32 x2, y2;

				touchData->nFingerNum = 2; 

				
				
				
				touchData->Point[0].X =(u32X * MS_TS_MSG21XX_X_MAX) / 2048;
				touchData->Point[0].Y = (u32Y * MS_TS_MSG21XX_Y_MAX ) / 2048;	

				
				if (delta_x > 2048)     
				{
					delta_x -= 4096;
				}
				if (delta_y > 2048)
				{
					delta_y -= 4096;
				}

				x2 = (u32)(u32X + delta_x);
				y2 = (u32)(u32Y + delta_y);

				
				
				touchData->Point[1].X = (x2 * MS_TS_MSG21XX_X_MAX) / 2048;
				touchData->Point[1].Y = (y2 * MS_TS_MSG21XX_Y_MAX ) /2048;	

				
			}
		}
      MSG21XX_PRINT("linmingchuang = %d.\n", touchData->nTouchKeyCode);
		
		if(touchData->nTouchKeyMode)
		{
			#if 0
			if (touchData->nTouchKeyCode == 1)
				touchkeycode = KEY_MENU;
			if (touchData->nTouchKeyCode == 2)
				touchkeycode = KEY_BACK;
			if (touchData->nTouchKeyCode == 4)
				touchkeycode = KEY_HOME;
			
			
			#else
			switch(touchData->nTouchKeyCode)
			{

				case 4:
					touchkeycode = KEY_BACK;
				break;
				case 1:
					touchkeycode = KEY_MENU;
				break;
				case 2:
					touchkeycode = KEY_HOMEPAGE;
				break;
				case 0x40:
				
				
				         
					if((msg21xx_irq)&&(!test_and_set_bit(0,&mstar_tp_status.irqen)))		 
					enable_irq(msg21xx_irq);
				     return ;
				case 0x80:
				
				
					
					if((msg21xx_irq)&&(!test_and_set_bit(0,&mstar_tp_status.irqen)))		 
					enable_irq(msg21xx_irq);
				     return;		 
			}
			#endif	
			if(preKeyStatus!=touchkeycode)
			{
				preKeyStatus=touchkeycode;
				
				
					
					if(touchkeycode == KEY_MENU)
					{
						input_report_key(input, BTN_TOUCH, 1);
						input_report_abs(input, ABS_MT_TOUCH_MAJOR, 1);
						input_report_abs(input, ABS_MT_POSITION_X, 110);
						input_report_abs(input, ABS_MT_POSITION_Y, 880);
						input_mt_sync(input);
				
					}

					if(touchkeycode == KEY_BACK)
					{
						input_report_key(input, BTN_TOUCH, 1);
						input_report_abs(input, ABS_MT_TOUCH_MAJOR, 1);
						input_report_abs(input, ABS_MT_POSITION_X, 330);
						input_report_abs(input, ABS_MT_POSITION_Y,880);
						input_mt_sync(input);
				
					}

					if(touchkeycode == KEY_HOMEPAGE)
					{
						input_report_key(input, BTN_TOUCH, 1);
					input_report_abs(input, ABS_MT_TOUCH_MAJOR, 1);
					input_report_abs(input, ABS_MT_POSITION_X, 220);
					input_report_abs(input, ABS_MT_POSITION_Y, 880);
					input_mt_sync(input);
				
				}

					
					
			}
			
			input_sync(input);
		}
        else
        {
		    preKeyStatus=0; 

            if((touchData->nFingerNum) == 0)   
            {
				
				
				input_report_key(input, BTN_TOUCH, 0);
				input_mt_sync(input);
				input_sync(input);
            }
            else 
            {

				for(i = 0;i < (touchData->nFingerNum);i++)
				{
					input_report_key(input, BTN_TOUCH, 1);
					input_report_abs(input, ABS_MT_TOUCH_MAJOR, 1);
					input_report_abs(input, ABS_MT_POSITION_X, touchData->Point[i].X);
					input_report_abs(input, ABS_MT_POSITION_Y, touchData->Point[i].Y);
					input_mt_sync(input);
					MSG21XX_PRINT("X[%d]=%d,Y[%d]=%d.\n",i, touchData->Point[i].X, i, touchData->Point[i].Y);
				}

				input_sync(input);
			}
		}
    }
    else
    {
        
        
        
		printk("err status in tp\n");
    }
	
irq_enable:
	if((msg21xx_irq)&&(!test_and_set_bit(0,&mstar_tp_status.irqen)))         
		enable_irq(msg21xx_irq);
   
}



static int msg21xx_ts_open(struct input_dev *dev)
{
	return 0;
}

static void msg21xx_ts_close(struct input_dev *dev)
{
	printk("msg21xx_ts_close\n");
}


static int msg21xx_init_input(void)
{
	int err;

	input = input_allocate_device();
	#if 0
	if (!input) {
		err = -ENOMEM;
		dev_err(&client->dev, "failed to allocate input device\n");
		goto exit_input_dev_alloc_failed;
	}
	#endif
	input->name = msg21xx_i2c_client->client->name;
	input->phys = "I2C";
	input->id.bustype = BUS_I2C;
	input->dev.parent = &msg21xx_i2c_client->client->dev;
	input->open = msg21xx_ts_open;
	input->close = msg21xx_ts_close;

	set_bit(EV_ABS, input->evbit);
	set_bit(EV_SYN, input->evbit);
	set_bit(EV_KEY, input->evbit);
	set_bit(BTN_TOUCH, input->keybit);
	

	set_bit(KEY_BACK, input->keybit);
	set_bit(KEY_MENU, input->keybit);
	set_bit(KEY_HOME, input->keybit);
	set_bit(KEY_SEARCH, input->keybit);

	input_set_abs_params(input, ABS_MT_TOUCH_MAJOR, 0, 1, 0, 0);
	input_set_abs_params(input, ABS_MT_POSITION_X, 0, MS_TS_MSG21XX_X_MAX, 0, 0);
	input_set_abs_params(input, ABS_MT_POSITION_Y, 0, MS_TS_MSG21XX_Y_MAX, 0, 0);

	err = input_register_device(input);
	if (err)
		goto fail_alloc_input;

fail_alloc_input:
	return 0;
}

static irqreturn_t msg21xx_interrupt(int irq, void *dev_id)
{
        MSG21XX_PRINT("%s: msg21xx_interrupt irq\n", __func__);
	if((msg21xx_irq)&&(test_and_clear_bit(0,&mstar_tp_status.irqen)))         
		disable_irq_nosync(msg21xx_irq);
	schedule_work(&msg21xx_wq);
	return IRQ_HANDLED;
}

static void msg2133x_GetType(void)
{
	u8 dbbus_tx_data[4];
	unsigned char dbbus_rx_data[2] = {0};

	_HalTscrHWReset();
	
	dbbusDWIICEnterSerialDebugMode();
	dbbusDWIICStopMCU();
	dbbusDWIICIICUseBus();
	dbbusDWIICIICReshape();
	mdelay(300);
	
	dbbus_tx_data[0] = 0x10;
	dbbus_tx_data[1] = 0x3C;
	dbbus_tx_data[2] = 0x60;
	dbbus_tx_data[3] = 0x55;
	HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);
	dbbus_tx_data[0] = 0x10;
	dbbus_tx_data[1] = 0x3C;
	dbbus_tx_data[2] = 0x61;
	dbbus_tx_data[3] = 0xAA;
	HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data, 4);


	
	dbbus_tx_data[0] = 0x10;  
	dbbus_tx_data[1] = 0x1E; 
	dbbus_tx_data[2] = 0xCC;
		
	HalTscrCDevWriteI2CSeq(FW_ADDR_MSG21XX, dbbus_tx_data,3);
	udelay(100);		
	HalTscrCReadI2CSeq(FW_ADDR_MSG21XX, &dbbus_rx_data[0], 2);
		 
	printk("weicn [1] = %d, [2] = %d.\n",dbbus_rx_data[0], dbbus_rx_data[1]);

  	msg3122x_type = dbbus_rx_data[0];
	
	dbbusDWIICIICNotUseBus();
    dbbusDWIICNotStopMCU();
    dbbusDWIICExitSerialDebugMode();
	
    return;
	
}

#if defined(__MSTAR_CTP_PS_ENABLE__)
static bool  msg2133_ps_mode_enable(bool enable)
{
	#define ADDR_MSG2133	0x62
	#define ADDR_MSG2133A	0x4A
	
	unsigned char dbbus_tx_data[4];
	static unsigned char msg2133_type = 0;
	int ret;
	
	if (msg3122x_type == 1)
		dbbus_tx_data[2] = ADDR_MSG2133;
	else if (msg3122x_type == 2)
		dbbus_tx_data[2] = ADDR_MSG2133A;
	else
		printk(KERN_ERR "msg2133 type is readed fail!!");
	
	if(enable)
	{
	      dbbus_tx_data[0] = 0x52;
	      dbbus_tx_data[1] = 0x00;
	      dbbus_tx_data[3] = 0xA0;
	      ret=HalTscrCDevWriteI2CSeq(MSG2133_TS_ADDR, &dbbus_tx_data[0], 4);
	}
	else
	{     
	      dbbus_tx_data[0] = 0x52;
	      dbbus_tx_data[1] = 0x00;
	      dbbus_tx_data[3] = 0xA1;
	      ret=HalTscrCDevWriteI2CSeq(MSG2133_TS_ADDR, &dbbus_tx_data[0], 4);
	}
	printk("weicn2 pls ctp ps %s: en = %d, msg3122x_type = %d.\n", 
		__func__, enable, msg3122x_type);
	if(ret<0)
		return false;
	return true;
} 
static void mstar2133_pls_irq_handler(void)
{
	printk("%s ===> mstar2133_pls_irq_handler ps_state = %d.\n", __func__, ps_state);
	input_report_abs(input_dev, ABS_DISTANCE, ps_state);
	input_sync(input_dev);
	mod_timer(&ps_timer, jiffies + msecs_to_jiffies(500) );
}

static int mstar2133_pls_enable(void)
{
	bool ret;
	printk("huanggq %s ==>ap3212c_pls_enable.\n", __func__);
	ret=msg2133_ps_mode_enable(true);
	mstar2133_pls_status=1;
	if(ret)
	{
	    printk("huanggq %s ==>msg2133_ps_mode_enable(true) OK.\n", __func__);
		mstar2133_pls_opened = 1;
		input_report_abs(input_dev, ABS_DISTANCE, 1);
		input_sync(input_dev);
		mod_timer(&ps_timer, jiffies + msecs_to_jiffies(200) );
		mstar2133_pls_enable_is_ok = 1;
	}
	else
	{
		mstar2133_pls_enable_is_ok = 0;
	}
	return 0;
}
static int mstar2133_pls_disable(void)
{
	bool ret;
	printk("huanggq %s ==>ap3212c_pls_disable.\n", __func__);
	ret=msg2133_ps_mode_enable(false);
	mstar2133_pls_status=0;
	if(ret)
	{
		printk("huanggq %s ==>msg2133_ps_mode_enable(false) OK.\n", __func__);
		mstar2133_pls_opened = 0;
		del_timer_sync(&ps_timer);
	}
	return 0;
}
static int mstar2133_pls_open(struct inode *inode, struct file *file)
{
	printk("huanggq %s\n", __func__);
	if (mstar2133_pls_opened)
		return -EBUSY;
	mstar2133_pls_opened = 1;
	return 0;
}
static int mstar2133_pls_release(struct inode *inode, struct file *file)
{
	printk("huanggq %s\n", __func__);
	mstar2133_pls_opened = 0;
	return 0;
}
static long mstar2133_pls_ioctl(struct file * file, unsigned int cmd, unsigned long arg)
{
	void __user *argp = (void __user *)arg;
	int flag;
	unsigned char data;
	printk("%s: cmd %d", __func__, _IOC_NR(cmd));
	printk("TP:  al3006_pls_ioctl\n");
	

	
	switch (cmd) {
		case LTR_IOCTL_SET_PFLAG:
		case LTR_IOCTL_SET_LFLAG:
			if (copy_from_user(&flag, argp, sizeof(flag))) {
				return -EFAULT;
			}
			if (flag < 0 || flag > 1) {
				return -EINVAL;
			}
			printk("TP:  %s: set flag=%d\n", __func__, flag);
			break;
		default:
			break;
	} 

	
	switch (cmd) {
		case LTR_IOCTL_GET_PFLAG:
			printk("TP:  LTR_IOCTL_GET_PFLAG\n");
			break;

		case LTR_IOCTL_GET_LFLAG:
			printk("TP:  LTR_IOCTL_GET_LFLAG\n");
			break;

		case LTR_IOCTL_GET_DATA:
			printk("TP:  LTR_IOCTL_GET_DATA\n");
			break;

		case LTR_IOCTL_SET_PFLAG:	
			printk("TP:  LTR_IOCTL_SET_PFLAGflag=%d\n",flag);
			if(flag==1){
				mstar2133_pls_enable();
			}
			else if(flag==0) {
				mstar2133_pls_disable();
			}
			break;
		case LTR_IOCTL_SET_LFLAG1:	
		case LTR_IOCTL_SET_LFLAG:
			break;	
		default:
			return -EINVAL;
	}

	
	switch (cmd) {
		case LTR_IOCTL_GET_PFLAG:
		case LTR_IOCTL_GET_LFLAG:
			if (copy_to_user(argp, &flag, sizeof(flag))) {
				return -EFAULT;
			}
			break;

		case LTR_IOCTL_GET_DATA:
			
			if (copy_to_user(argp, &data, sizeof(data))) {
				return -EFAULT;
			}
			break;

		default:
			break;
	}

	return 0;
}


 static struct file_operations mstar2133_pls_fops = {
	 .owner 			 = THIS_MODULE,
	 .open				 = mstar2133_pls_open,
	 .release			 = mstar2133_pls_release,
	 .unlocked_ioctl 	 = mstar2133_pls_ioctl,
 };
 static struct miscdevice mstar2133_pls_device = {
	.minor = MISC_DYNAMIC_MINOR,
	.name = MstarALSPS_DEVICE_NAME,
	.fops = &mstar2133_pls_fops,
};
#endif	

#ifdef CONFIG_OF
static struct msg_ts_platform_data * _msg21xx_ts_parse_dt(struct device *dev)
{
	struct msg_ts_platform_data *pdata;
	struct device_node *np = dev->of_node;
	int ret;

	pdata = kzalloc(sizeof(*pdata), GFP_KERNEL);
	if (!pdata) {
		dev_err(dev, "Could not allocate struct msg_ts_platform_data");
		return NULL;
	}
	pdata->reset_gpio_number = of_get_gpio(np, 0);
	if(pdata->reset_gpio_number < 0){
		dev_err(dev, "fail to get reset_gpio_number\n");
		goto fail;
	}
	pdata->irq_gpio_number = of_get_gpio(np, 1);
	if(pdata->reset_gpio_number < 0){
		dev_err(dev, "fail to get reset_gpio_number\n");
		goto fail;
	}
	ret = of_property_read_string(np, "vdd_name", &pdata->vdd_name);
	if(ret){
		dev_err(dev, "fail to get vdd_name\n");
		goto fail;
	}

	return pdata;
fail:
	kfree(pdata);

	return NULL;
}
#endif

static int msg21xx_probe(struct i2c_client *client, const struct i2c_device_id *id)
{
	struct msg_ts_platform_data *pdata = client->dev.platform_data;
	struct msg_ts_struct *tsdata;
	
	
	
	
	int  err = 0;

	printk("%s: msg21xx_probe irq\n", __func__);
	
 #ifdef CONFIG_OF
	struct device_node *np = client->dev.of_node;
	if (np && !pdata){
		pdata = _msg21xx_ts_parse_dt(&client->dev);
		if(pdata){
			client->dev.platform_data = pdata;
		}
		else{
		       dev_err(&client->dev, "Failed to allocate driver data!\n");
			err = -ENOMEM;
			goto exit;
		}
	}
#endif

	msg21xx_i2c_client=tsdata = kzalloc(sizeof(*tsdata), GFP_KERNEL);	
	
	if (!tsdata ) {
		dev_err(&client->dev, "Failed to allocate driver data!\n");
		err = -ENOMEM;
		goto exit;
	}
	
    tsdata->platform_data = pdata;

      
       
#if 1
	tsdata->reg_vdd = regulator_get(&client->dev, pdata->vdd_name);
#else
	tsdata->reg_vdd = regulator_get(&client->dev, REGU_NAME_TP);
#endif
	
	msg21xx_ts_pininit(pdata->irq_gpio_number,pdata->reset_gpio_number);
	msg21xx_rst_pin = pdata->reset_gpio_number;
	client->irq = msg21xx_config_irq_pins(pdata->irq_gpio_number);
	

	msg21xx_poweron(tsdata->reg_vdd);

	msg21xx_reset(pdata->reset_gpio_number);
	
	INIT_WORK(&msg21xx_wq, msg21xx_data_disposal);

	msg21xx_i2c_client->client = client;
	 msg21xx_init_input();
	set_bit(0,&mstar_tp_status.irqen);
	err = request_irq(msg21xx_irq, msg21xx_interrupt,
							IRQF_TRIGGER_RISING, "msg21xx", NULL);  
	if (err != 0) {
		printk("%s: cannot register irq\n", __func__);
		goto exit;
	}
	#ifdef CONFIG_HAS_EARLYSUSPEND
	early_suspend.level = EARLY_SUSPEND_LEVEL_BLANK_SCREEN +1;   
	early_suspend.suspend = msg21xx_suspend;
	early_suspend.resume = msg21xx_resume;
	register_early_suspend(&early_suspend);
	#endif
#if defined(__MSTAR_CTP_PS_ENABLE__)
	err = misc_register(&mstar2133_pls_device);
	if (err) {
		printk("%s: mstar2133_pls_device register failed err = %d \n", __func__,err);
	}
	input_dev = input_allocate_device();
	if (!input_dev) 
	{
		input_free_device(input_dev);
		printk("%s: input allocate device failed\n", __func__);
	}
	else
	{
		input_dev->name = MstarALSPS_INPUT_NAME;
		input_dev->phys  = MstarALSPS_INPUT_NAME;
		input_dev->id.bustype = BUS_I2C;
		input_dev->id.vendor = 0x0001;
		input_dev->id.product = 0x0001;
		input_dev->id.version = 0x0010;
		__set_bit(EV_ABS, input_dev->evbit);	
		input_set_abs_params(input_dev, ABS_DISTANCE, 0, 1, 0, 0);
		input_set_abs_params(input_dev, ABS_MISC, 0, 100001, 0, 0);
		err = input_register_device(input_dev);
		if (err < 0)
		{
			printk("%s: input device regist failed err = %d \n", __func__,err);
		}
		setup_timer(&ps_timer, mstar2133_pls_irq_handler, 0 );
	}
	msg2133x_GetType();
#endif	
	msg2133x_GetType();
#ifdef TYN_VIRTAUL_KEY_FRAMEWORK
	fts_creat_virtual_key_sysfs();  
#endif
	
	
#ifdef __FIRMWARE_UPDATE__
	touch_ctrl_init(0);
	firmware_class = class_create(THIS_MODULE, "ms-touchscreen-msg20xx");
    if (IS_ERR(firmware_class))
        pr_err("Failed to create class(firmware)!\n");
    firmware_cmd_dev = device_create(firmware_class,
                                     NULL, 0, NULL, "device");
    if (IS_ERR(firmware_cmd_dev))
        pr_err("Failed to create device(firmware_cmd_dev)!\n");

    
    if (device_create_file(firmware_cmd_dev, &dev_attr_version) < 0)
        pr_err("Failed to create device file(%s)!\n", dev_attr_version.attr.name);
	if (device_create_file(firmware_cmd_dev, &dev_attr_firmware_id) < 0)
        pr_err("Failed to create device file(%s)!\n", dev_attr_firmware_id.attr.name);
    
    if (device_create_file(firmware_cmd_dev, &dev_attr_update) < 0)
        pr_err("Failed to create device file(%s)!\n", dev_attr_update.attr.name);

    
    if (device_create_file(firmware_cmd_dev, &dev_attr_data) < 0)
        pr_err("Failed to create device file(%s)!\n", dev_attr_data.attr.name);
	
    if (device_create_file(firmware_cmd_dev, &dev_attr_clear) < 0)
        pr_err("Failed to create device file(%s)!\n", dev_attr_clear.attr.name);

	dev_set_drvdata(firmware_cmd_dev, NULL);

	FwDataCnt=0;
#endif

	#ifdef AUTO_UPDATE
  #ifndef __MSG_2133_BIN__
  	#error "please include firmware array"
  #else
  fm_major_version = MSG_2133_BIN[0x3077] + (MSG_2133_BIN[0x3076] << 8);
  fm_minor_version = MSG_2133_BIN[0x3075] + (MSG_2133_BIN[0x3074] << 8);
  mdelay(100);
 firmware_version_store(firmware_cmd_dev,0,0,(size_t)i);
 printk("fw_version =%s  major_version =%d  minor_version =%d fm_major_version =%d fm_minor_version=%d\n", fw_version,major_version,minor_version,fm_major_version,fm_minor_version);
  if((major_version == fm_major_version) &&(minor_version < fm_minor_version)) 
 {
 	schedule_work(&msg21xx_wq_gao);
 }
 else
 {
	printk("firmware version check okay \n"); 		
 }
 
 
 	#endif
#endif

	return 0;

exit:
	return err;
}


static int touch_ctrl_open(struct inode *inode, struct file *filp) 
{ 
  printk("%s\n", __func__); 
  return 0;   
} 
 
static ssize_t touch_ctrl_write(struct file *filp, const char *buf, size_t count, loff_t *f_pos) 
{		  
  printk("%s, calibration %s %d\n", __func__, buf, count);	
  
  
  return 0;
} 
static ssize_t touch_ctrl_read (struct file *file, char *buf, size_t count, loff_t *offset)
{
  printk("touch_ctrl_read calibration\n"); 
  return 0; 
}

static long touch_ctrl_ioctl(struct file * file, unsigned int cmd, unsigned long arg)
{
	struct ty_touch_fmupgrade_S  bufarg;
	int iret;
	unsigned char *pBuf;
	u8 bRet = 0;
	unsigned long  ulVer;
	
	
	if (0 == arg)
	{
		printk("%s:arg null pointer.\n",__func__);
		return -EFAULT;
	}
	
	if (copy_from_user(&bufarg, (void *) arg, sizeof(bufarg))) 
	{
		MSG21XX_PRINT("%s:null pointer.\n",__func__);
		return -EFAULT;
	}

	printk("%s:cmd=0x%x.\n",__func__,cmd);
	
	switch (cmd) 
	{
		case TYN_TOUCH_FWVER:
			printk("%s:getver.\n",__func__);
			if (NULL == bufarg.bufAddr)
			{
				printk("%s:bufAddr null pointer.\n",__func__);
				return -EFAULT;
			}
			printk("%s:getver 1.\n",__func__);
			
			if ((0>= bufarg.bufLength )||( sizeof(unsigned long) < bufarg.bufLength ))
			{
				printk("%s:bufLength null pointer.\n",__func__);
				return -EFAULT;
			}			
			
			printk("%s:getver 2\n",__func__);
			
			pBuf = kzalloc(bufarg.bufLength, GFP_KERNEL);
			if (0 == pBuf)
			{
				printk("%s:alloc buffer failed.\n",__func__);
				return 0;
			}

			if (copy_from_user(pBuf, (void *)bufarg.bufAddr, bufarg.bufLength)) 
			{
				printk("%s:get buffer error.\n",__func__);
				return -EFAULT;
			}
			printk("%s:getver 3.\n",__func__);

			
			ulVer = 0;
			
			
	#if defined(NV_TOUCH_FT)
			mdelay(200);
			bRet = fts_GetFWVer(&ulVer);
			if(0 > bRet) 
			{
				*(unsigned long*)bufarg.bufAddr = 0;
				printk("%s:FT_GetFWVer failed. \n",__func__);
				kfree(pBuf);
				return -EFAULT;
			}
	#endif

			*(( unsigned long *)bufarg.bufAddr) = ulVer;
			
			
			if( pBuf ) kfree(pBuf);
			
			break;
			
		case TYN_TOUCH_FMUPGRADE:
			if (0 == bufarg.bufAddr)
			{
				printk("%s:null pointer.\n",__func__);
				return 0;
			}
			
			pBuf =&temp[0][0]; 
			if (0 == pBuf)
			{
				printk("%s:alloc buffer failed.\n",__func__);
				return 0;
			}
			
			if (copy_from_user(pBuf, (void *) bufarg.bufAddr, bufarg.bufLength)) 
			{
				printk("%s:get buffer error.\n",__func__);
				return -EAGAIN;
			}
			mdelay(200);
			bRet = fts_GetFWVer(&ulVer);
			if(0 > bRet) 
			{
				printk("%s:FT_GetFWVer failed. \n",__func__);
				return -EFAULT;
			}

			if((ulVer >> 16) != (pBuf[0x3077] + (pBuf[0x3076] << 8)))
			{
				printk("%s:major_version  do not match. \n",__func__);
				return -EFAULT;
			}
			
			
			
			
			
			
			
     #if defined(NV_TOUCH_FT)
			if( TYN_TOUCH_FOCALTECH == bufarg.touchType)
			{
				iret = firmware_update_store(0,0,0,0);
				if(iret)
				{
					printk("update focaltech firmware failed.\n");
				}
				
				return iret;
			}
    #endif
		
			break;
		default:
			printk("%s:Invalid command.\n",__func__);
			
	}
	
	return 0;
}

static int touch_ctrl_close(struct inode *inode, struct file *filp) 
{ 
  printk("%s\n", __func__); 
  return 0; 
} 

struct file_operations ty_touch_ctrl_fops_msg = 
{ 
	.write = touch_ctrl_write,
	.read = touch_ctrl_read, 
	.open = touch_ctrl_open, 
	.release = touch_ctrl_close, 
	.unlocked_ioctl	 = touch_ctrl_ioctl,
}; 

static int touch_ctrl_init(void *touch) 
{ 
  int ret = 0; 
  struct device *fts_chr_device;

  ret = alloc_chrdev_region(&ty_touch_ctrl.devno, 0, 1, "touch_ctrl"); 
  if(ret)
  { 
	printk("%s, can't alloc chrdev\n", __func__); 
  } 
  printk("%s, register chrdev(%d, %d)\n", __func__, MAJOR(ty_touch_ctrl.devno), MINOR(ty_touch_ctrl.devno)); 
		 
  cdev_init(&ty_touch_ctrl.cdev, &ty_touch_ctrl_fops_msg);
 
  ty_touch_ctrl.cdev.owner = THIS_MODULE; 
  ty_touch_ctrl.cdev.ops = &ty_touch_ctrl_fops_msg;
  
  ret = cdev_add(&ty_touch_ctrl.cdev, ty_touch_ctrl.devno, 1); 
  if(ret < 0)
  { 
	printk("%s, add char devive error, ret %d\n", __func__, ret); 
  } 

  ty_touch_ctrl.class = class_create(THIS_MODULE, "fts_touch_ctrl"); 
  if(IS_ERR(ty_touch_ctrl.class)){ 
	printk("%s, creating class error\n", __func__); 
  } 

  fts_chr_device=device_create(ty_touch_ctrl.class, NULL, ty_touch_ctrl.devno, NULL, "fts_fw_entry");
  if(NULL == fts_chr_device){
	printk("%s, create device, error\n", __func__);
	class_destroy(ty_touch_ctrl.class);
  }

  return (int)touch; 
} 




static int msg21xx_remove(struct i2c_client *client)
{
	return 0;
}

static void msg21xx_ts_pininit(int irq_pin, int rst_pin)
{
	printk(KERN_INFO "%s [irq=%d];[rst=%d]\n",__func__,irq_pin,rst_pin);
    msg21xx_irq =	gpio_request(irq_pin, TS_IRQ_PIN);

	gpio_request(rst_pin, TS_RESET_PIN);
}

static int  msg21xx_config_irq_pins(int gpio_irq)
{
	gpio_direction_input(gpio_irq);	
	msg21xx_irq=gpio_to_irq(gpio_irq);


	return msg21xx_irq;
}



static void msg21xx_reset(int reset_pin)
{
	printk("msg21xx_reset\n");
	gpio_direction_output(reset_pin, 1);
	gpio_set_value(reset_pin, 1);
    gpio_set_value(reset_pin, 0);
	mdelay(200);
	gpio_set_value(reset_pin,1);
	mdelay(50);
}

struct regulator *tsp_regulator_33 = NULL;
static void msg21xx_poweron(struct regulator *reg_vdd)
{
	int err = 0;
	printk(KERN_INFO "==%s==\n", __func__);
	
	err =regulator_set_voltage(reg_vdd,2800000,2800000);

	if (err)
		pr_err("zinitix:could not set to 3300mv.\n");
	
	regulator_enable(reg_vdd);
	

	msleep(20);
}


static const struct i2c_device_id msg21xx_id[] = {
	{ MSG21XX_TS_DEVICE, MSG2133_TS_ADDR },
	{ }
};
MODULE_DEVICE_TABLE(i2c, msg21xx_id);


static struct i2c_driver msg21xx_driver = {
	.driver = {
		   .name = MSG21XX_TS_DEVICE,
		   .owner = THIS_MODULE,
	},
	.probe = msg21xx_probe,
	.remove = msg21xx_remove,
	.id_table = msg21xx_id,
};




#if I2C_BOARD_INFO_METHOD

static int __init msg21xx_init(void)
{
	int err;
	printk("caoj msg21xx_init");
	err = i2c_add_driver(&msg21xx_driver);
	if (err) {
		printk(KERN_WARNING "msg21xx  driver failed "
		       "(errno = %d)\n", err);
	} else {
		printk("Successfully added driver %s\n",
		          msg21xx_driver.driver.name);
	}
	return err;
}

static void __exit msg21xx_cleanup(void)
{
	i2c_del_driver(&msg21xx_driver);
}

#else 

int sprd_add_i2c_device(struct sprd_i2c_setup_data *i2c_set_data, struct i2c_driver *driver)
{
	struct i2c_board_info info;
	struct i2c_adapter *adapter;
	struct i2c_client *client;
	int ret,err;


	TS_DBG("%s : i2c_bus=%d; slave_address=0x%x; i2c_name=%s",__func__,i2c_set_data->i2c_bus, \
		    i2c_set_data->i2c_address, i2c_set_data->type);

	memset(&info, 0, sizeof(struct i2c_board_info));
	info.addr = i2c_set_data->i2c_address;
	strlcpy(info.type, i2c_set_data->type, I2C_NAME_SIZE);
	if(i2c_set_data->irq > 0)
		info.irq = i2c_set_data->irq;

	adapter = i2c_get_adapter( i2c_set_data->i2c_bus);
	if (!adapter) {
		printk("%s: can't get i2c adapter %d\n",
			__func__,  i2c_set_data->i2c_bus);
		err = -ENODEV;
		goto err_driver;
	}

	client = i2c_new_device(adapter, &info);
	if (!client) {
		printk("%s:  can't add i2c device at 0x%x\n",
			__func__, (unsigned int)info.addr);
		err = -ENODEV;
		goto err_driver;
	}

	i2c_put_adapter(adapter);

	ret = i2c_add_driver(driver);
	if (ret != 0) {
		printk("%s: can't add i2c driver\n", __func__);
		err = -ENODEV;
		goto err_driver;
	}

	return 0;

err_driver:
	return err;
}

void sprd_del_i2c_device(struct i2c_client *client, struct i2c_driver *driver)
{
	TS_DBG("%s : slave_address=0x%x; i2c_name=%s",__func__, client->addr, client->name);
	i2c_unregister_device(client);
	i2c_del_driver(driver);
}

static int __init msg21xx_init(void)
{
	int msg21xx_irq;

	printk("%s\n", __func__);

	msg21xx_irq=msg21xx_ts_config_pins();
	msg21xx_ts_setup.i2c_bus = 0;
	msg21xx_ts_setup.i2c_address = MSG2133_TS_ADDR;
	strcpy (msg21xx_ts_setup.type,MSG21XX_TS_NAME);
	msg21xx_ts_setup.irq = msg21xx_irq;
	return sprd_add_i2c_device(&msg21xx_ts_setup, &msg21xx_ts_driver);
}

static void __exit msg21xx_cleanup(void)
{
	printk("%s\n", __func__);
	sprd_del_i2c_device(this_client, &msg21xx_ts_driver);
}
#endif

module_init(msg21xx_init);
module_exit(msg21xx_cleanup);

MODULE_AUTHOR("Mstar semiconductor");
MODULE_DESCRIPTION("Driver for msg21xx Touchscreen Controller");
MODULE_LICENSE("GPL");



