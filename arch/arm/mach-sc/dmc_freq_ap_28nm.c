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
#include <linux/init.h>
#include <linux/platform_device.h>
#include <linux/delay.h>
#include <linux/i2c.h>
#include <linux/spi/spi.h>
#include <linux/gpio.h>
#include <linux/irq.h>
#include <linux/input/matrix_keypad.h>
#include <mach/hardware.h>
#include <mach/__sc8830_dmc_dfs.h>

#include "mach/chip_x30g/dram_phy_28nm.h"

#define REG32(x)                           (*((volatile uint32 *)(x)))

#define DFS_PARAM_ADDR	(0x1C0C)
#define DFS_CALC_PARAM_ADDR	(0x1F80)
#define UMCTL_REG_BASE (0x30000000)
#define PUBL_REG_BASE  (0x30010000)
#define UART1_PHYS_ADDR (0x70100000)


typedef unsigned long int	uint32;

static inline void uart_putch(uint32 c)
{
	REG32(UART1_PHYS_ADDR) = c;
}__attribute__((always_inline))

static inline uint32 reg_bits_set(uint32 addr,uint32 start_bitpos,uint32 bit_num,uint32 value)
{
	
	volatile uint32 bit_mask = (1 << bit_num) - 1;
	volatile uint32 reg_data = REG32(addr);

	reg_data &= ~(bit_mask<<start_bitpos);
	reg_data |= ((value&bit_mask)<<start_bitpos);

	REG32(addr) = reg_data;

	return 0;
}__attribute__((always_inline))

static inline  void move_upctl_state_to_self_refresh(void)
{
	volatile uint32 val;
	DMC_UMCTL_REG_INFO_PTR_T p_umctl_reg = (DMC_UMCTL_REG_INFO_PTR_T)UMCTL_REG_BASE;

	p_umctl_reg->umctl_pwrctl = BIT_PWRCTL_SELFREF_SW;

	
	val = p_umctl_reg->umctl_stat;
	while ((val & (BIT_STAT_SELFREF_TYPE | BIT_STAT_OP_MODE)) != 0x23) {
		val = p_umctl_reg->umctl_stat;
	}
}__attribute__((always_inline))

static inline  void move_upctl_state_exit_self_refresh(void )
{
	volatile uint32 val;
	DMC_UMCTL_REG_INFO_PTR_T p_umctl_reg = (DMC_UMCTL_REG_INFO_PTR_T)UMCTL_REG_BASE;

	p_umctl_reg->umctl_pwrctl = 0x00;

	
	val = p_umctl_reg->umctl_stat;
	while ((val &  BIT_STAT_OP_MODE) != 0x1) {
		val = p_umctl_reg->umctl_stat;
	}

}__attribute__((always_inline))

#if 0
static inline void disable_ddrphy_pll(void) {
        DMC_PUBL_REG_INFO_PTR_T p_publ_reg = (DMC_PUBL_REG_INFO_PTR_T) PUBL_REG_BASE;
	p_publ_reg->publ_pir |= BIT_PIR_PLLBYP;
}__attribute__((always_inline))

static inline void enable_ddrphy_pll(void) {
        DMC_PUBL_REG_INFO_PTR_T p_publ_reg = (DMC_PUBL_REG_INFO_PTR_T) PUBL_REG_BASE;
	p_publ_reg->publ_pir &= ~BIT_PIR_PLLBYP;
}__attribute__((always_inline))

static inline  void disable_cam_command_deque(void)
{
	DMC_UMCTL_REG_INFO_PTR_T p_umctl_reg = (DMC_UMCTL_REG_INFO_PTR_T)UMCTL_REG_BASE;
	p_umctl_reg->umctl_dbg[1] |= BIT_DBG1_DIS_DQ;
}__attribute__((always_inline))

static inline  void enable_cam_command_deque(void)
{
	DMC_UMCTL_REG_INFO_PTR_T p_umctl_reg = (DMC_UMCTL_REG_INFO_PTR_T)UMCTL_REG_BASE;
	p_umctl_reg->umctl_dbg[1] &= ~BIT_DBG1_DIS_DQ;
}__attribute__((always_inline))

static inline uint32 dqs_gating_training(uint32 new_clk)
{
	volatile uint32 s_pgcr, s_dsgcr, i;
	DMC_PUBL_REG_INFO_PTR_T p_publ_reg = (DMC_PUBL_REG_INFO_PTR_T) PUBL_REG_BASE;

	
	p_publ_reg->publ_pgcr[1] &= ~(0x1 << 25);
	for(i = 0; i < 2; i++);
	p_publ_reg->publ_pgcr[1] |= (0x1 << 25);

	
	s_pgcr = p_publ_reg->publ_pgcr[3];
	p_publ_reg->publ_pgcr[3] &= ~((0x3 << 3) | (0x1 << 24));

	
	s_dsgcr = p_publ_reg->publ_dsgcr;
	p_publ_reg->publ_dsgcr &= ~(0x03 << 6);

	if( new_clk == 200 ) {
		p_publ_reg->publ_dtpr[3] = 0x1;
	}
	else if (new_clk == 400){
		p_publ_reg->publ_dtpr[3] = 0xa;
	}

	
	p_publ_reg->publ_pir |= ((1 << 10)|(1 << 0));

	while( (p_publ_reg->publ_pgsr[0] & (0x1 << 0)) != 0x1 );
	
	if( p_publ_reg->publ_pgsr[0] & (1<<22) ){
		while(1);
	}

	p_publ_reg->publ_pgcr[3] = s_pgcr;
	p_publ_reg->publ_dsgcr = s_dsgcr;
}__attribute__((always_inline))
#endif

static inline  void wait_queue_complete(void)
{
	volatile uint32 value_temp;
	DMC_UMCTL_REG_INFO_PTR_T p_umctl_reg = (DMC_UMCTL_REG_INFO_PTR_T)UMCTL_REG_BASE;

	while(1) {
		value_temp = p_umctl_reg->umctl_dbgcam;
		if (((value_temp & BIT_DBGCAM_WR_PP_EPTY) != 0) &&
			((value_temp & BIT_DBGCAM_RD_PP_EPTY) != 0)) {

			return;
		}
	}
}__attribute__((always_inline))

static inline void exit_lowpower_mode(uint32 *reg_store)
{
	volatile uint32 val;
        DMC_UMCTL_REG_INFO_PTR_T p_umctl_reg = (DMC_UMCTL_REG_INFO_PTR_T)UMCTL_REG_BASE;
#if 0
	p_umctl_reg->umctl_pwrctl = BIT_PWRCTL_DFICLK_DIS;
	val = p_umctl_reg->umctl_stat;
	
	while((val & 0x7) != 1) {
		val = p_umctl_reg->umctl_stat;
	}
#endif

	
	REG32(SPRD_PMU_PHYS + 0xF8) &= ~((3 << 30) );

	
	reg_store[0] = p_umctl_reg->umctl_hwlpctl;
	p_umctl_reg->umctl_hwlpctl &= ~0x03;
	

	
	reg_store[1] = p_umctl_reg->umctl_pwrctl;
	p_umctl_reg->umctl_pwrctl = 0;
	
	val = p_umctl_reg->umctl_stat;
	while ((val &  BIT_STAT_OP_MODE) != 0x1) {
		val = p_umctl_reg->umctl_stat;
	}

	
	p_umctl_reg->umctl_dfilpcfg[0] &= ~(1 << 8);

}__attribute__((always_inline))

static inline void enable_lowpower_mode(uint32 *reg_store)
{
        DMC_UMCTL_REG_INFO_PTR_T p_umctl_reg = (DMC_UMCTL_REG_INFO_PTR_T)UMCTL_REG_BASE;

	
	p_umctl_reg->umctl_dfilpcfg[0] |= (1 << 8);

	
	p_umctl_reg->umctl_hwlpctl = reg_store[0];

	
	p_umctl_reg->umctl_pwrctl = reg_store[1];

	
	REG32(SPRD_PMU_PHYS + 0xF8) |= ((3 << 30) );

}__attribute__((always_inline))

static inline void ddr_cam_command_dequeue(uint32 isEnable)
{
        DMC_UMCTL_REG_INFO_PTR_T p_umctl_reg = (DMC_UMCTL_REG_INFO_PTR_T)UMCTL_REG_BASE;

	if(isEnable) {
		p_umctl_reg->umctl_dbg[1] &= ~BIT_DBG1_DIS_DQ;
	}
	else {
		p_umctl_reg->umctl_dbg[1] |= BIT_DBG1_DIS_DQ;
	}
}__attribute__((always_inline))


static inline void ddr_timing_update(ddr_dfs_v2_t *timing_param)
{
	DMC_UMCTL_REG_INFO_PTR_T p_umctl_reg = (DMC_UMCTL_REG_INFO_PTR_T)UMCTL_REG_BASE;
	DMC_PUBL_REG_INFO_PTR_T p_publ_reg = (DMC_PUBL_REG_INFO_PTR_T) PUBL_REG_BASE;
	publ_calc_t *calc = (publ_calc_t *)DFS_CALC_PARAM_ADDR;

	
	
	p_umctl_reg->umctl_rfshtmg = timing_param->umctl_rfshtmg;
	p_umctl_reg->umctl_rfshctl3 ^= (1<<1);

	
	p_umctl_reg->umctl_dramtmg[0] = timing_param->umctl_dramtmg0;
	p_umctl_reg->umctl_dramtmg[1] = timing_param->umctl_dramtmg1;
	p_umctl_reg->umctl_dramtmg[2] = timing_param->umctl_dramtmg2;
	p_umctl_reg->umctl_dramtmg[3] = timing_param->umctl_dramtmg3;
	p_umctl_reg->umctl_dramtmg[4] = timing_param->umctl_dramtmg4;
	p_umctl_reg->umctl_dramtmg[5] = timing_param->umctl_dramtmg5;
	p_umctl_reg->umctl_dramtmg[7] = timing_param->umctl_dramtmg7;
	p_umctl_reg->umctl_dramtmg[8] = timing_param->umctl_dramtmg8;

	p_umctl_reg->umctl_dfitmg[0] = timing_param->umctl_dfitmg0;
	p_umctl_reg->umctl_init[3] = timing_param->umctl_init3;
	p_umctl_reg->umctl_zqctl[0] = timing_param->umctl_zqctl0;
	p_umctl_reg->umctl_zqctl[1] = timing_param->umctl_zqctl1;

	p_publ_reg->publ_mr[2] = timing_param->publ_mr2;

	p_publ_reg->publ_dx0gtr = timing_param->publ_dx0gtr;
	p_publ_reg->publ_dx1gtr = timing_param->publ_dx1gtr;
	p_publ_reg->publ_dx2gtr = timing_param->publ_dx2gtr;
	p_publ_reg->publ_dx3gtr = timing_param->publ_dx3gtr;

	p_publ_reg->publ_pgcr[3] = timing_param->publ_pgcr3;
	p_publ_reg->publ_acmdlr = calc->publ_acmdlr;
	p_publ_reg->publ_dx0mdlr = calc->publ_dx0mdlr;
	p_publ_reg->publ_dx1mdlr = calc->publ_dx1mdlr;
	p_publ_reg->publ_dx2mdlr = calc->publ_dx2mdlr;
	p_publ_reg->publ_dx3mdlr = calc->publ_dx3mdlr;
	p_publ_reg->publ_aclcdlr = calc->publ_aclcdlr;
	p_publ_reg->publ_dx0lcdlr[0] = calc->publ_dx0lcdlr0;
	p_publ_reg->publ_dx0lcdlr[1] = calc->publ_dx0lcdlr1;
	p_publ_reg->publ_dx0lcdlr[2] = calc->publ_dx0lcdlr2;
	p_publ_reg->publ_dx1lcdlr[0] = calc->publ_dx1lcdlr0;
	p_publ_reg->publ_dx1lcdlr[1] = calc->publ_dx1lcdlr1;
	p_publ_reg->publ_dx1lcdlr[2] = calc->publ_dx1lcdlr2;
	p_publ_reg->publ_dx2lcdlr[0] = calc->publ_dx2lcdlr0;
	p_publ_reg->publ_dx2lcdlr[1] = calc->publ_dx2lcdlr1;
	p_publ_reg->publ_dx2lcdlr[2] = calc->publ_dx2lcdlr2;
	p_publ_reg->publ_dx3lcdlr[0] = calc->publ_dx3lcdlr0;
	p_publ_reg->publ_dx3lcdlr[1] = calc->publ_dx3lcdlr1;
	p_publ_reg->publ_dx3lcdlr[2] = calc->publ_dx3lcdlr2;

	p_publ_reg->publ_dsgcr = timing_param->publ_dsgcr;
	p_publ_reg->publ_dtpr[0] = timing_param->publ_dtpr0;
	p_publ_reg->publ_dtpr[1] = timing_param->publ_dtpr1;
	p_publ_reg->publ_dtpr[2] = timing_param->publ_dtpr2;
	p_publ_reg->publ_dtpr[3] = timing_param->publ_dtpr3;

}__attribute__((always_inline))

static inline void ddr_clk_set(uint32 new_clk, ddr_dfs_v2_t *timing)
{
	volatile uint32 i;
	uint32 reg_store[3];

	DMC_UMCTL_REG_INFO_PTR_T p_umctl_reg = (DMC_UMCTL_REG_INFO_PTR_T)UMCTL_REG_BASE;
	DMC_PUBL_REG_INFO_PTR_T p_publ_reg = (DMC_PUBL_REG_INFO_PTR_T) PUBL_REG_BASE;

	uart_putch('d');
	exit_lowpower_mode(&(reg_store[0]));

#if 0
REG32(0x8F001000)= 0x11223344;

for (i = 0; i < 0x20; i ++)
{
	REG32(0x1F00 + (i << 2)) = 0xAAAAAAAA;
}
#endif
	
	move_upctl_state_to_self_refresh();

	
	
	ddr_cam_command_dequeue(0);

	
	p_umctl_reg->umctl_dfimisc &= ~BIT_DFIMISC_DFI_COMP_EN;
	wait_queue_complete();

	
	
	reg_store[2] = REG32(SPRD_PMU_PHYS+0x00D0);
	REG32(SPRD_PMU_PHYS+0x00D0) &= ~((1 << 6) | 0x07);
	for(i = 0; i < 0x2; i++);

	switch(new_clk) {
		case 192:
		{
			reg_bits_set((SPRD_AONCKG_PHYS + 0x0024), 0x8, 2, 0x1);
			for(i = 0; i < 0x2; i++);

			reg_bits_set((SPRD_AONCKG_PHYS + 0x0024), 0x0, 2, 0x2);
			for(i = 0; i < 0x2; i++);
			break;
		}

		case 200:
		{
			
			reg_bits_set((SPRD_AONCKG_PHYS + 0x0024), 0x8, 2, 0x1);
			for(i = 0; i < 0x2; i++);

			reg_bits_set((SPRD_AONCKG_PHYS + 0x0024), 0x0, 2, 0x3);
			for(i = 0; i < 0x2; i++);
			break;
		}

		case 384:
		{
			
			
			
			
			
			
			
			
			reg_bits_set((SPRD_AONCKG_PHYS + 0x0024), 0x8, 2, 0x0);
			for(i = 0; i < 0x2; i++);

			reg_bits_set((SPRD_AONCKG_PHYS + 0x0024), 0x0, 2, 0x2);
			for(i = 0; i < 0x2; i++);

			break;
		}

		case 400:
		case 466:
		case 533:
		{
			
			
			
			
			
			
			
			
			
			
		#if 0
			
			reg_val = REG32(REG_AON_APB_DPLL_CFG1);
			reg_val |= 1 << 10; 		
			reg_val &= ~(0xFFFFF << 12 | 0x3f);
			reg_val |= (KINT(DPLL_CLK, DPLL_REFIN) & 0xFFFFF) << 12;
			reg_val |= (NINT(DPLL_CLK, DPLL_REFIN)) & 0x3f;
			REG32(REG_AON_APB_DPLL_CFG1)= reg_val;

			reg_val = REG32(REG_AON_APB_DPLL_CFG);
			reg_val &= ~(3 << 24); 
			reg_val |= (3 << 24); 
			REG32(REG_AON_APB_DPLL_CFG) = reg_val;
		#endif

			
			reg_bits_set((SPRD_AONCKG_PHYS+0x0024), 0x8, 2, 0x0);
			for(i = 0; i < 0x2; i++);

			
			reg_bits_set((SPRD_AONCKG_PHYS+0x0024), 0x0, 2, 0x3);
			for(i = 0; i < 0x2; i++);

			break;
		}

		default:
			break;
	}

	
	REG32(SPRD_PMU_PHYS+0x00D0) = reg_store[2];
	for(i = 0; i < 0x2; i++);

	
	
	p_publ_reg->publ_pgcr[1] |= (0x1 << 26);
	for(i = 0; i < 0x2; i++);
	while((p_publ_reg->publ_pgsr[1] & (1<<30)) == 0);

	p_publ_reg->publ_pir |=  BIT_PIR_DCALBYP;
	for(i = 0; i < 0x2; i++);
	while ((p_publ_reg->publ_pgsr[0] & 0x01) != 1);

	
	ddr_timing_update(timing);

	
	p_publ_reg->publ_pgcr[1] &= ~(0x1 << 26);
	for(i = 0; i < 0x2; i++);
	p_publ_reg->publ_pir &= ~BIT_PIR_DCALBYP;
	for(i = 0; i < 0x2; i++);

	
	p_umctl_reg->umctl_dfimisc |= BIT_DFIMISC_DFI_COMP_EN;

	uart_putch('f');
	
	move_upctl_state_exit_self_refresh();

	
	p_umctl_reg->umctl_mrctrl[1] = (2 << 8) | (timing->publ_mr2 & 0xFF);
	p_umctl_reg->umctl_mrctrl[0] = (3 << 4) | (1 << 31);
	while((p_umctl_reg->umctl_mrstat & 0x01) != 0);

#if 0
	
	dqs_gating_training(new_clk);
#endif

	
	ddr_cam_command_dequeue(1);

	
	enable_lowpower_mode(&(reg_store[0]));
#if 0
for (i = 0; i < 0x20; i ++)
{
	REG32(0x1F00 + (i << 2)) = REG32(0x8F001000);
}

for (i = 0; i < 0x20; i ++)
{
	if (REG32(0x1F00 + (i << 2)) != 0x11223344) {

		while(1);
	}
}
#endif

	uart_putch('s');
}__attribute__((always_inline))

static inline  ddr_dfs_v2_t *get_clk_timing( uint32 clk )
{
	volatile uint32 i;
	ddr_dfs_v2_t *timing;
	publ_calc_t *calc;

	timing = (ddr_dfs_v2_t *)(DFS_PARAM_ADDR);
	calc = (publ_calc_t *)DFS_CALC_PARAM_ADDR;

	for (i = 0; i < 5; i++) {
		if (clk == timing->ddr_clk) {
			if (clk == calc->ddr_clk) {
				return timing;
			}
		}
		timing++;
	}

	return (ddr_dfs_v2_t *)0;
}__attribute__((always_inline))

inline void dev_freq_set(unsigned long req)
{
	u32 clk;
	ddr_dfs_v2_t *timing;

	
	clk = (req & EMC_CLK_FREQ_MASK) >> EMC_CLK_FREQ_OFFSET;
	
	

	timing = get_clk_timing(clk);
	if (timing != NULL) {
		if(timing->ddr_clk != clk) {
			uart_putch('d');
			uart_putch('f');
			uart_putch('s');
			uart_putch('e');
			uart_putch('r');
			uart_putch('r');
			uart_putch('o');
			uart_putch('r');
			uart_putch('\n');
			while(1);
		}

		ddr_clk_set(clk, timing);
	}
} __attribute__((always_inline))

void emc_dfs_main(unsigned long flag)
{
	volatile uint32 reg, val;
	
	
	
	asm volatile (
			"mrc p15, 0, %0, c1, c0, 0 \n"
			"ldr %1, =0x1005 \n"
			"bic %0, %0, %1 \n"
			"mcr p15, 0, %0, c1, c0, 0\n"
			"ldr sp, =0x1B00 \n"
			"ldr r11, =0x1F00 \n"
			: "=r"(reg), "=r"(val)
			);

	dev_freq_set(flag); 
	
	asm volatile (
			"ldr r0, =cpu_resume \n"
			"sub r0, r0, #0xc0000000 \n"
			"add r0, r0, #0x80000000 \n"
			"mov pc, r0 \n"
			);
}
