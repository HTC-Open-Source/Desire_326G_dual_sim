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
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/init.h>
#include <linux/slab.h>
#include <linux/delay.h>
#include <linux/interrupt.h>
#include <linux/i2c.h>
#include <linux/err.h>
#include <linux/clk.h>
#include <linux/of.h>
#include <linux/of_device.h>
#include <linux/of_i2c.h>

#include <asm/io.h>

#include <mach/globalregs.h>

#ifdef CONFIG_ARCH_SCX35
#include <mach/hardware.h>
#include <mach/sci.h>
#include <mach/sci_glb_regs.h>
#endif

#define SPRD_I2C_CTL_ID	(6)

#define I2C_CTL	0x0000
#define I2C_CMD	0x0004
#define I2C_CLKD0	0x0008
#define I2C_CLKD1	0x000C
#define I2C_RST	0x0010
#define I2C_CMD_BUF	0x0014
#define I2C_CMD_BUF_CTL	0x0018

#define I2C_CTL_INT	(1 << 0)	
#define I2C_CTL_ACK	(1 << 1)	
#define I2C_CTL_BUSY	 (1 << 2)	
#define I2C_CTL_IE	(1 << 3)	
#define I2C_CTL_EN	(1 << 4)	
#define I2C_CTL_SCL_LINE	(1 << 5)	
#define I2C_CTL_SDA_LINE	(1 << 6)	
#define I2C_CTL_NOACK_INT_EN	(1 << 7)	
#define I2C_CTL_NOACK_INT_STS		(1 << 8)	
#define I2C_CTL_NOACK_INT_CLR	(1 << 9)	

#define I2C_CMD_INT_ACK	(1 << 0)	
#define I2C_CMD_TX_ACK	(1 << 1)	
#define I2C_CMD_WRITE	(1 << 2)	
#define I2C_CMD_READ	(1 << 3)	
#define I2C_CMD_STOP	(1 << 4)	
#define I2C_CMD_START	(1 << 5)	
#define I2C_CMD_ACK	(1 << 6)	
#define I2C_CMD_BUSY	(1 << 7)	
#define I2C_CMD_DATA	0xFF00	

#define I2C_RST_RST	(1 << 0)	

#define I2C_CTL_CMDBUF_EN	(1 << 0)	
#define I2C_CTL_CMDBUF_EXEC	(1 << 1)	

#ifdef CONFIG_I2C_RESUME_EARLY
#include <linux/syscore_ops.h>
static struct platform_device *pdev_chip_i2c[SPRD_I2C_CTL_ID];
#endif

enum i2c_mode_type{
	 cmd_byte_mode =0,
	 cmd_buf_mode	
};
struct sprd_i2c {
	struct i2c_msg *msg;
	struct i2c_adapter adap;
	void __iomem *membase;
	struct clk *clk;
	int irq;
	enum i2c_mode_type  i2c_mode;
};

struct sprd_platform_i2c {
	unsigned int normal_freq;	
	unsigned int fast_freq;	
	unsigned int min_freq;	
};

static struct sprd_platform_i2c sprd_platform_i2c_default = {
	.normal_freq = 100 * 1000,
	.fast_freq = 400 * 1000,
	.min_freq = 10 * 1000,
};

static struct sprd_i2c *sprd_i2c_ctl_id[SPRD_I2C_CTL_ID];


static inline void dump_i2c_reg(struct sprd_i2c *pi2c)
{
	printk(KERN_ERR ": ======dump i2c-%d reg=======\n", pi2c->adap.nr);
	printk(KERN_ERR ": I2C_CTRL:0x%x\n",__raw_readl(pi2c->membase + I2C_CTL));
	printk(KERN_ERR ": I2C_CMD:0x%x\n",__raw_readl(pi2c->membase + I2C_CMD));
	printk(KERN_ERR ": I2C_DVD0:0x%x\n",__raw_readl(pi2c->membase + I2C_CLKD0));
	printk(KERN_ERR ": I2C_DVD1:0x%x\n",__raw_readl(pi2c->membase + I2C_CLKD1));
	printk(KERN_ERR ": I2C_RST:0x%x\n",__raw_readl(pi2c->membase + I2C_RST));
	printk(KERN_ERR ": I2C_CMD_BUF:0x%x\n",__raw_readl(pi2c->membase + I2C_CMD_BUF));
	printk(KERN_ERR ": I2C_CMD_BUF_CTL:0x%x\n",__raw_readl(pi2c->membase + I2C_CMD_BUF_CTL));
}

static inline struct sprd_platform_i2c *sprd_i2c_get_platformdata(struct device
								  *dev)
{
	if (dev != NULL && dev->platform_data != NULL)
		return (struct sprd_platform_i2c *)dev->platform_data;

	return &sprd_platform_i2c_default;
}

static inline int
sprd_i2c_poll_ctl_status(struct sprd_i2c *pi2c, unsigned long bit)
{
	int loop_cntr = 5000;

	do {
		udelay(2);
	}
	while (!(__raw_readl(pi2c->membase + I2C_CTL) & bit)
	       && (--loop_cntr > 0));

	if (loop_cntr > 0)
		return 1;
	else
		return -1;
}

static inline int
sprd_i2c_poll_cmd_status(struct sprd_i2c *pi2c, unsigned long bit)
{
	int loop_cntr = 5000;

	do {
		udelay(1);
	}
	while ((__raw_readl(pi2c->membase + I2C_CMD) & bit)
	       && (--loop_cntr > 0));

	if (loop_cntr > 0)
		return 1;
	else{
		dump_i2c_reg(pi2c);
		dump_stack();
		return -1;
	}
}

static inline int sprd_i2c_wait_int(struct sprd_i2c *pi2c)
{
	return sprd_i2c_poll_ctl_status(pi2c, I2C_CTL_INT);
}

static inline int sprd_i2c_wait_busy(struct sprd_i2c *pi2c)
{
	return sprd_i2c_poll_cmd_status(pi2c, I2C_CMD_BUSY);
}

static inline int sprd_i2c_wait_ack(struct sprd_i2c *pi2c)
{
	return sprd_i2c_poll_cmd_status(pi2c, I2C_CMD_ACK);
}

static inline void sprd_i2c_clear_int(struct sprd_i2c *pi2c)
{
	unsigned int cmd = 0;

	sprd_i2c_wait_busy(pi2c);

	cmd = (__raw_readl(pi2c->membase + I2C_CMD) & 0xff00) | I2C_CMD_INT_ACK;
	__raw_writel(cmd, pi2c->membase + I2C_CMD);
}

static inline int sprd_wait_trx_done(struct sprd_i2c *pi2c)
{
	int rc;

	rc = sprd_i2c_wait_int(pi2c);
	if (rc < 0) {
		dev_err(&pi2c->adap.dev, "%s() err! rc=%d\n", __func__, rc);
		dump_i2c_reg(pi2c);
		return rc;
	}

	sprd_i2c_clear_int(pi2c);

	return sprd_i2c_wait_ack(pi2c);
}
static void sprd_i2c_buf_reset(struct sprd_i2c *pi2c)
{
	volatile unsigned  int cmd_buf_rst;

	cmd_buf_rst = __raw_readl(pi2c->membase+I2C_RST);
	cmd_buf_rst |= (I2C_RST_RST);
	__raw_writel(cmd_buf_rst, pi2c->membase+I2C_RST);
}

static int sprd_i2c_buf_read(struct sprd_i2c *pi2c, char *buf, int count)
{
	int i = 0;
	int rc = 0;
	int cmd_start_len=0;
	unsigned int  start_buf[2]={0};
	volatile u32 value ;
	u8 *buff = buf;
	unsigned int cmd_read;
	volatile unsigned  int cmd_buf_ctl;
	cmd_read =I2C_CMD_READ;
	
	if(count >0)
	{
		start_buf[0]  = (pi2c->msg->addr & 0x7f) << 1;
		cmd_start_len++;
		start_buf[0] |= 0x1;
		start_buf[0] = (start_buf[0]<<8) | I2C_CMD_START | I2C_CMD_WRITE ;

		__raw_writel(start_buf[0],pi2c->membase+I2C_CMD_BUF);

		for(i =0;i < count; i++)
		{
			__raw_writel(cmd_read,pi2c->membase+I2C_CMD_BUF);
		}
		cmd_read = (I2C_CMD_READ|I2C_CMD_TX_ACK);
		__raw_writel(cmd_read,pi2c->membase+I2C_CMD_BUF);

		cmd_read = (I2C_CMD_STOP);
		__raw_writel(cmd_read,pi2c->membase+I2C_CMD_BUF);
		
		cmd_buf_ctl = __raw_readl(pi2c->membase+I2C_CMD_BUF_CTL);
		cmd_buf_ctl |= (I2C_CTL_CMDBUF_EXEC);
		__raw_writel(cmd_buf_ctl, pi2c->membase+I2C_CMD_BUF_CTL);
	}
	
	rc = sprd_wait_trx_done(pi2c);
	if (rc < 0) {
		dev_dbg(&pi2c->adap.dev, "%s() rc=%d\n", __func__,rc);
		sprd_i2c_buf_reset(pi2c);
		return rc;
	} 
	while (cmd_start_len --)
	{
		value = __raw_readl(pi2c->membase + I2C_CMD_BUF);
	}
	for ( i =0; i < count; i++ )
	{
		value = __raw_readl(pi2c->membase + I2C_CMD_BUF) ;
		*buff++ =(value >> 8);
	}
	sprd_i2c_buf_reset(pi2c);
	buf = buff;
	return rc;
}

static int sprd_i2c_buf_write(struct sprd_i2c *pi2c, char *buf, int count)
{
	int i;
	int rc = 0;
	unsigned int cmd;
	int cmd_start_len=0;
	unsigned int start_buf=0;
	volatile unsigned int cmd_buf_ctl;
	
	start_buf = ((pi2c->msg->addr & 0x7f) << 1)&0xfe;
	start_buf = (start_buf<<8) | I2C_CMD_START | I2C_CMD_WRITE;
	if(count >0){
		__raw_writel(start_buf,pi2c->membase+I2C_CMD_BUF);
		 for(i =0;i < count ;i++)
		 {
			cmd = *buf++;
			cmd = (cmd <<8) |I2C_CMD_WRITE;
			__raw_writel(cmd,pi2c->membase+I2C_CMD_BUF);
		}
		
		cmd = I2C_CMD_STOP;	
	       __raw_writel(cmd,pi2c->membase+I2C_CMD_BUF);

		cmd_buf_ctl = __raw_readl(pi2c->membase+I2C_CMD_BUF_CTL);
		cmd_buf_ctl |= (I2C_CTL_CMDBUF_EXEC);
		__raw_writel(cmd_buf_ctl, pi2c->membase+I2C_CMD_BUF_CTL);
		
	}
	else
		return -1;

	rc = sprd_wait_trx_done(pi2c);
	if (rc < 0) {
		dev_dbg(&pi2c->adap.dev, "%s() rc=%d\n", __func__,rc);
		sprd_i2c_buf_reset(pi2c);
		return rc;
	} 
	sprd_i2c_buf_reset(pi2c);
	return rc;
}


static int sprd_i2c_write_byte(struct sprd_i2c *pi2c, char byte, int stop, int is_last_msg)
{
	int rc = 0;
	int cmd;

	if (stop && is_last_msg) {
		cmd = (byte << 8) | I2C_CMD_WRITE | I2C_CMD_STOP;
	} else {
		cmd = (byte << 8) | I2C_CMD_WRITE;
	}

	dev_dbg(&pi2c->adap.dev, "%s() cmd=%x\n", __func__, cmd);
	__raw_writel(cmd, pi2c->membase + I2C_CMD);

	rc = sprd_wait_trx_done(pi2c);
	return rc;
}

static int sprd_i2c_read_byte(struct sprd_i2c *pi2c, char *byte, int stop)
{
	int rc = 0;
	int cmd;

	if (stop) {
		cmd = I2C_CMD_READ | I2C_CMD_STOP | I2C_CMD_TX_ACK;
	} else {
		cmd = I2C_CMD_READ;
	}
	__raw_writel(cmd, pi2c->membase + I2C_CMD);
	dev_dbg(&pi2c->adap.dev, "%s() cmd=%x\n", __func__, cmd);

	rc = sprd_wait_trx_done(pi2c);
	if (rc < 0) {
		dev_err(&pi2c->adap.dev, "%s() err! rc=%d\n", __func__, rc);
		return rc;
	}

	*byte = (unsigned char)(__raw_readl(pi2c->membase + I2C_CMD) >> 8);
	dev_dbg(&pi2c->adap.dev, "%s() byte=%x, cmd reg=%x\n", __func__, *byte,
		__raw_readl(pi2c->membase + I2C_CMD));

	return rc;
}

static int
sprd_i2c_writebytes(struct sprd_i2c *pi2c, const char *buf, int count,
		    int is_last_msg)
{
	int ii;
	int rc = 0;

	for (ii = 0; rc >= 0 && ii != count; ++ii)
		rc = sprd_i2c_write_byte(pi2c, buf[ii], ii == count - 1,
					 is_last_msg);
	return rc;
}

static int sprd_i2c_readbytes(struct sprd_i2c *pi2c, char *buf, int count)
{
	int ii;
	int rc = 0;

	for (ii = 0; rc >= 0 && ii != count; ++ii)
		rc = sprd_i2c_read_byte(pi2c, &buf[ii], ii == count - 1);

	return rc;
}

static int sprd_i2c_send_target_addr(struct sprd_i2c *pi2c, struct i2c_msg *msg)
{
	int rc = 0;
	int cmd = 0;
	int cmd2 = 0;
	int tmp = 0;

	if (msg->flags & I2C_M_TEN) {
		cmd = 0xf0 | (((msg->addr >> 8) & 0x03) << 1);
		cmd2 = msg->addr & 0xff;
	} else {
		cmd = (msg->addr & 0x7f) << 1;
	}

	if (msg->flags & I2C_M_RD)
		cmd |= 1;

	tmp = __raw_readl(pi2c->membase + I2C_CTL);

	tmp = __raw_readl(pi2c->membase + I2C_CTL);
	__raw_writel(tmp | I2C_CTL_EN | I2C_CTL_IE, pi2c->membase + I2C_CTL);

	tmp = __raw_readl(pi2c->membase + I2C_CTL);

	cmd = (cmd << 8) | I2C_CMD_START | I2C_CMD_WRITE;
	__raw_writel(cmd, pi2c->membase + I2C_CMD);

	rc = sprd_wait_trx_done(pi2c);
	if (rc < 0) {
		return rc;
	}

	if ((msg->flags & I2C_M_TEN) && (!(msg->flags & I2C_M_RD))) {
		cmd2 = (cmd2 << 8) | I2C_CMD_WRITE;
		__raw_writel(cmd2, pi2c->membase + I2C_CMD);

		rc = sprd_wait_trx_done(pi2c);
		if (rc < 0) {
			return rc;
		}
	}

	return rc;
}
static int sprd_i2c_handle_buf_msg(struct i2c_adapter *i2c_adap, struct i2c_msg *pmsg)
{
	struct sprd_i2c *pi2c = i2c_adap->algo_data;
	int rc;

	if ((pmsg->flags & I2C_M_RD)) {
		return sprd_i2c_buf_read(pi2c, pmsg->buf, pmsg->len);
	} else {
		return sprd_i2c_buf_write(pi2c, pmsg->buf, pmsg->len);
	}
}
static int
sprd_i2c_handle_msg(struct i2c_adapter *i2c_adap, struct i2c_msg *pmsg,
		    int is_last_msg)
{
	struct sprd_i2c *pi2c = i2c_adap->algo_data;
	int rc;

	dev_dbg(&i2c_adap->dev, "%s() flag=%x, adr=%x, len=%d\n", __func__,
		pmsg->flags, pmsg->addr, pmsg->len);

	rc = sprd_i2c_send_target_addr(pi2c, pmsg);
	if (rc < 0) {
		dev_err(&i2c_adap->dev, "%s() rc=%d\n", __func__, rc);
		dump_i2c_reg(pi2c);
		return rc;
	}

	if ((pmsg->flags & I2C_M_RD)) {
		return sprd_i2c_readbytes(pi2c, pmsg->buf, pmsg->len);
	} else {
		return sprd_i2c_writebytes(pi2c, pmsg->buf, pmsg->len,
					   is_last_msg);
	}
}

static int
sprd_i2c_master_xfer(struct i2c_adapter *i2c_adap, struct i2c_msg *msgs,
		     int num)
{
	int im = 0;
	int ret = 0;
	struct sprd_i2c *pi2c = i2c_adap->algo_data;
	clk_prepare_enable(pi2c->clk);

	dev_dbg(&i2c_adap->dev, "%s() msg num=%d\n", __func__, num);
	pi2c ->msg = msgs;

	for (im = 0; ret >= 0 && im != num; im++) {
		dev_dbg(&i2c_adap->dev, "%s() msg im=%d\n", __func__, im);
		if	(pi2c->i2c_mode == cmd_byte_mode) {
				ret = sprd_i2c_handle_msg(i2c_adap, &msgs[im], im == num - 1);
		}
		else if ( pi2c->i2c_mode == cmd_buf_mode) {
			ret = sprd_i2c_handle_buf_msg(i2c_adap, &msgs[im]);
		}
	}
	clk_disable_unprepare(pi2c->clk);

	return (ret >= 0)? im : -1;
}

static u32 sprd_i2c_func(struct i2c_adapter *adap)
{
	return I2C_FUNC_I2C | I2C_FUNC_SMBUS_EMUL;
}

static const struct i2c_algorithm sprd_i2c_algo = {
	.master_xfer = sprd_i2c_master_xfer,
	.functionality = sprd_i2c_func,
};

static void sprd_i2c_set_clk(struct sprd_i2c *pi2c, unsigned int freq)
{
	unsigned int apb_clk;
	unsigned int i2c_div;

	apb_clk = 26000000;
#ifdef CONFIG_ARCH_SCX15
	i2c_div = apb_clk / (4 * freq) - 3;
#else
	i2c_div = apb_clk / (4 * freq) - 1;
#endif

	__raw_writel(i2c_div & 0xffff, pi2c->membase + I2C_CLKD0);
	__raw_writel(i2c_div >> 16, pi2c->membase + I2C_CLKD1);

}

void sprd_i2c_ctl_chg_clk(unsigned int id_nr, unsigned int freq)
{
	unsigned int tmp;
	clk_prepare_enable(sprd_i2c_ctl_id[id_nr]->clk);

	tmp = __raw_readl(sprd_i2c_ctl_id[id_nr]->membase + I2C_CTL);
	__raw_writel(tmp & (~I2C_CTL_EN),
		     sprd_i2c_ctl_id[id_nr]->membase + I2C_CTL);
	tmp = __raw_readl(sprd_i2c_ctl_id[id_nr]->membase + I2C_CTL);

	sprd_i2c_set_clk(sprd_i2c_ctl_id[id_nr], freq);

	tmp = __raw_readl(sprd_i2c_ctl_id[id_nr]->membase + I2C_CTL);
	__raw_writel(tmp | I2C_CTL_EN,
		     sprd_i2c_ctl_id[id_nr]->membase + I2C_CTL);
	tmp = __raw_readl(sprd_i2c_ctl_id[id_nr]->membase + I2C_CTL);
	clk_disable_unprepare(sprd_i2c_ctl_id[id_nr]->clk);
	
}

EXPORT_SYMBOL_GPL(sprd_i2c_ctl_chg_clk);

static int sprd_i2c_clk_init(struct sprd_i2c *pi2c)
{
#if defined(CONFIG_ARCH_SCX35)
		char buf[256] = { 0 };
		if (unlikely(pi2c->adap.nr >= 5)) 
			strcpy(buf, "clk_i2c");
		else
			sprintf(buf, "clk_i2c%d", pi2c->adap.nr);
		dev_info(&pi2c->adap.dev, "%s buf=%s", __func__, buf);
		
		pi2c->clk = clk_get(&pi2c->adap.dev, buf);
		if (IS_ERR(pi2c->clk)) {
			return -ENODEV;
		}

#elif defined(CONFIG_ARCH_SC8825)
		
		sprd_greg_set_bits(REG_TYPE_GLOBAL, (0x07 << 29) | BIT(4), GR_GEN0);
		
		sprd_greg_set_bits(REG_TYPE_GLOBAL, (0x07 << 2) | 0x01, GR_SOFT_RST);
		sprd_greg_clear_bits(REG_TYPE_GLOBAL, (0x07 << 2) | 0x01, GR_SOFT_RST);
		
		__raw_writel(I2C_RST_RST, pi2c->membase + I2C_RST);
		__raw_writel(0, pi2c->membase + I2C_RST);
#endif
return 0;

}

static void sprd_i2c_enable(struct sprd_i2c *pi2c)
{
	unsigned int tmp;
	struct sprd_platform_i2c *pdata;

	tmp = __raw_readl(pi2c->membase + I2C_CTL);
	__raw_writel(tmp & ~I2C_CTL_EN, pi2c->membase + I2C_CTL);
	tmp = __raw_readl(pi2c->membase + I2C_CTL);
	__raw_writel(tmp & ~I2C_CTL_IE, pi2c->membase + I2C_CTL);
	tmp = __raw_readl(pi2c->membase + I2C_CMD_BUF);
	__raw_writel(tmp & ~I2C_CTL_CMDBUF_EN, pi2c->membase + I2C_CMD_BUF_CTL);

	pdata = sprd_i2c_get_platformdata(pi2c->adap.dev.parent);
	dev_dbg(&pi2c->adap.dev, "%s() freq=%d\n", __func__,
		pdata->normal_freq);
	sprd_i2c_set_clk(pi2c, pdata->normal_freq);

	tmp = __raw_readl(pi2c->membase + I2C_CTL);
	__raw_writel(tmp | I2C_CTL_EN | I2C_CTL_IE, pi2c->membase + I2C_CTL);

	__raw_writel(I2C_CMD_INT_ACK, pi2c->membase + I2C_CMD);
	if(pi2c->i2c_mode == cmd_buf_mode){
		tmp = __raw_readl(pi2c->membase + I2C_CMD_BUF);
		__raw_writel(tmp | I2C_CTL_CMDBUF_EN, pi2c->membase + I2C_CMD_BUF_CTL);
	}

}

static int sprd_i2c_probe(struct platform_device *pdev)
{
	struct sprd_i2c *pi2c;
	struct resource *res;
	int ret;
	struct device_node *np = pdev->dev.of_node;
	u32 val = 0;

	if (np)
		pdev->id = of_alias_get_id(np, "i2c");

	pi2c = kzalloc(sizeof(struct sprd_i2c), GFP_KERNEL);
	if (!pi2c) {
		ret = -ENOMEM;
		goto out;
	}

	res = platform_get_resource(pdev, IORESOURCE_MEM, 0);
	if (!res) {
		ret = -ENODEV;
		goto free_adapter;
	}
#if 0
	if (!request_mem_region(res->start, resource_size(res), "sc8810-i2c")) {
		printk("I2C:request_mem_region failed!\n");
		ret = -EBUSY;
		goto free_adapter;
	}
#endif

	i2c_set_adapdata(&pi2c->adap, pi2c);
	snprintf(pi2c->adap.name, sizeof(pi2c->adap.name), "%s", "sprd-i2c");
	pi2c->adap.owner = THIS_MODULE;
	pi2c->adap.retries = 3;
	pi2c->adap.algo = &sprd_i2c_algo;
	pi2c->adap.algo_data = pi2c;
	pi2c->adap.dev.parent = &pdev->dev;
	pi2c->adap.nr = pdev->id;
	pi2c->membase = (void *)(res->start);
	pi2c->adap.dev.of_node = pdev->dev.of_node;
	
	ret=of_property_read_u32(pdev->dev.of_node, "sprd,i2c-mode", &val);
	if (ret) {
		dev_err(&pdev->dev, "i2c%d do not have buf mode config in dts,ret =%d\n",pdev->id,ret);
	}
	pi2c->i2c_mode = val;
	
	dev_info(&pdev->dev, "%s() id=%d, base=%p \n", __func__, pi2c->adap.nr,
		 pi2c->membase);
	ret = sprd_i2c_clk_init(pi2c);
	if (ret) {
		dev_err(&pdev->dev, "get src clk failed\n");
		goto release_region;
	}
	
	clk_prepare_enable(pi2c->clk);
	sprd_i2c_enable(pi2c);
	
	clk_disable_unprepare(pi2c->clk);


	ret = i2c_add_numbered_adapter(&pi2c->adap);
	if (ret < 0) {
		dev_err(&pdev->dev, "add_adapter failed!\n");
		goto release_region;
	}

	sprd_i2c_ctl_id[pdev->id] = pi2c;
	platform_set_drvdata(pdev, pi2c);

#ifdef CONFIG_I2C_RESUME_EARLY
	pdev_chip_i2c[pdev->id] = pdev;
#endif
	of_i2c_register_devices(&pi2c->adap);

	return 0;

release_region:
	
free_adapter:
	kfree(pi2c);
out:
	return ret;
}

static int sprd_i2c_remove(struct platform_device *pdev)
{
	struct sprd_i2c *pi2c = platform_get_drvdata(pdev);
	

	i2c_del_adapter(&pi2c->adap);
	kfree(pi2c);

	

	platform_set_drvdata(pdev, NULL);

#ifdef CONFIG_I2C_RESUME_EARLY
	pdev_chip_i2c[pdev->id] = NULL;
#endif

	return 0;
}

#if defined (CONFIG_PM) && defined(CONFIG_ARCH_SCX35)
struct i2c_regs {
	unsigned long ctl;
	unsigned long cmd;
	unsigned long div0;
	unsigned long div1;
	unsigned long rst;
	unsigned long cmd_buf;
	unsigned long cmd_buf_ctl;

	
};

static struct i2c_regs l2c_saved_regs[SPRD_I2C_CTL_ID];
static int i2c_controller_suspend(struct platform_device *pdev,
				      pm_message_t state)
{
	struct sprd_i2c *pi2c = platform_get_drvdata(pdev);

	if (pi2c && (pi2c->adap.nr < ARRAY_SIZE(l2c_saved_regs))) {
		clk_prepare_enable(pi2c->clk);		
		l2c_saved_regs[pi2c->adap.nr].ctl = __raw_readl(pi2c->membase + I2C_CTL);
		l2c_saved_regs[pi2c->adap.nr].cmd = __raw_readl(pi2c->membase + I2C_CMD);
		l2c_saved_regs[pi2c->adap.nr].div0 = __raw_readl(pi2c->membase + I2C_CLKD0);
		l2c_saved_regs[pi2c->adap.nr].div1 = __raw_readl(pi2c->membase + I2C_CLKD1);
		l2c_saved_regs[pi2c->adap.nr].rst = __raw_readl(pi2c->membase + I2C_RST);
		l2c_saved_regs[pi2c->adap.nr].cmd_buf = __raw_readl(pi2c->membase + I2C_CMD_BUF);
		l2c_saved_regs[pi2c->adap.nr].cmd_buf_ctl = __raw_readl(pi2c->membase + I2C_CMD_BUF_CTL);
	}
	if (pi2c && !IS_ERR(pi2c->clk))
		clk_disable_unprepare(pi2c->clk);
	return 0;
}

static int i2c_controller_resume(struct platform_device *pdev)
{
	unsigned int tmp;
	struct sprd_i2c *pi2c = platform_get_drvdata(pdev);

	if (pi2c && !IS_ERR(pi2c->clk))
		clk_prepare_enable(pi2c->clk);
	if (pi2c) {
		tmp = __raw_readl( pi2c->membase + I2C_CTL);
		__raw_writel(tmp & (~I2C_CTL_EN), pi2c->membase + I2C_CTL);
		__raw_writel(l2c_saved_regs[pi2c->adap.nr].div0, pi2c->membase + I2C_CLKD0);
		__raw_writel(l2c_saved_regs[pi2c->adap.nr].div1, pi2c->membase + I2C_CLKD1);
		__raw_writel(l2c_saved_regs[pi2c->adap.nr].ctl, pi2c->membase + I2C_CTL);
		__raw_writel(l2c_saved_regs[pi2c->adap.nr].cmd, pi2c->membase + I2C_CMD);
		__raw_writel(l2c_saved_regs[pi2c->adap.nr].rst, pi2c->membase + I2C_RST);
		__raw_writel(l2c_saved_regs[pi2c->adap.nr].cmd_buf, pi2c->membase + I2C_CMD_BUF);
		__raw_writel(l2c_saved_regs[pi2c->adap.nr].cmd_buf_ctl, pi2c->membase + I2C_CMD_BUF_CTL);
		clk_disable_unprepare(pi2c->clk);
	}
	return 0;
}

#ifdef CONFIG_I2C_RESUME_EARLY
static int i2c_controller_suspend_late(void)
{
	int i;
	pm_message_t state = {
		.event = 0
	};

	for (i = 0; i < ARRAY_SIZE(sprd_i2c_ctl_id); i++) {
		if (pdev_chip_i2c[i] == NULL)
			continue;
		i2c_controller_suspend(pdev_chip_i2c[i], state);
	}

	return 0;
}

static void i2c_controller_resume_early(void)
{
	int i;

	for (i = 0; i < ARRAY_SIZE(sprd_i2c_ctl_id); i++) {
		if (pdev_chip_i2c[i] == NULL)
			continue;
		i2c_controller_resume(pdev_chip_i2c[i]);
	}
}

static struct syscore_ops sprd_i2c_syscore_ops = {
	.suspend = i2c_controller_suspend_late,
	.resume = i2c_controller_resume_early,
};

static int __init sprd_i2c_syscore_init(void)
{
	register_syscore_ops(&sprd_i2c_syscore_ops);
	return 0;
}
subsys_initcall(sprd_i2c_syscore_init);
#endif 
#else
#define i2c_controller_suspend	NULL
#define i2c_controller_resume	NULL
#endif

static struct of_device_id sprd_i2c_of_match[] = {
	{ .compatible = "sprd,i2c", },
	{ }
};

static struct platform_driver sprd_i2c_driver = {
	.probe = sprd_i2c_probe,
	.remove = sprd_i2c_remove,
	.driver = {
		   .owner = THIS_MODULE,
		   .name = "sprd-i2c",
		   .of_match_table = of_match_ptr(sprd_i2c_of_match),
		   },
#ifndef CONFIG_I2C_RESUME_EARLY
	.suspend = i2c_controller_suspend,
	.resume = i2c_controller_resume,
#endif
};

static int __init sprd_i2c_init(void)
{
	return platform_driver_register(&sprd_i2c_driver);
}

subsys_initcall(sprd_i2c_init);

static void __exit sprd_i2c_exit(void)
{
	platform_driver_unregister(&sprd_i2c_driver);
}

module_exit(sprd_i2c_exit);

MODULE_DESCRIPTION("sprd iic algorithm and driver");
MODULE_AUTHOR("hao.liu, <hao.liu@spreadtrum.com>");
MODULE_LICENSE("GPL");
