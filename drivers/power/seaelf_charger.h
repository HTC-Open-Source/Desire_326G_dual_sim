/* under the terms of the GNU General Public License version 2 as published   */
/* See the GNU General Public License for more details.						  */
/* You should have received a copy of the GNU General Public License along	  */
/* with this program.  If not, see <http://www.gnu.org/licenses/>.			  */

#ifndef	__SEAELF_CHARGER_H
#define	__SEAELF_CHARGER_H __FILE__

#include <linux/kernel.h>
#include <linux/err.h>
#include <linux/i2c.h>
#include <linux/slab.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/power_supply.h>
#include <linux/workqueue.h>
#include "table.h"

#define		REG_CHARGER_VOLTAGE			0x00
#define		REG_T34_CHG_VOLTAGE			0x01
#define		REG_T45_CHG_VOLTAGE			0x02
#define			CHG_VOLT_STEP					25	
#define		REG_WAKEUP_VOLTAGE			0x03
#define			WK_VOLT_STEP					100	
#define		REG_RECHARGE_HYSTERESIS		0x04
#define			RECHG_VOLT_STEP					50	
#define		REG_MIN_VSYS_VOLTAGE		0x05
#define			VSYS_VOLT_STEP					200	

#define		REG_CHARGE_CURRENT			0x10
#define			CHG_CURRT_STEP					100	
#define		REG_WAKEUP_CURRENT			0x11
#define			WK_CURRT_STEP					10	
#define		REG_END_CHARGE_CURRENT		0x12
#define			EOC_CURRT_STEP					10	
#define		REG_VBUS_LIMIT_CURRENT		0x13
#define			VBUS_ILMT_STEP					100	

#define		REG_SAFETY_TIMER			0x20
#define			WAKEUP_TIMER_MASK				0x0F
#define			WK_TIMER_15MIN					0x01	
#define			WK_TIMER_30MIN					0x02	
#define			WK_TIMER_45MIN					0x03	
#define			WK_TIMER_60MIN					0x04	
#define			CC_TIMER_MASK					0xF0
#define			CC_TIMER_120MIN					0x10	
#define			CC_TIMER_180MIN					0x20	
#define			CC_TIMER_240MIN					0x30	
#define			CC_TIMER_300MIN					0x40	

#define		REG_CHARGER_CONTROL			0x30
#define			RTHM_SELECT						0x01	

#define		REG_VBUS_STATUS				0x40
#define			VSYS_OVP_FLAG					0x01	
#define			VBUS_UVP_FLAG					0x10	
#define			VBUS_OK_FLAG					0x20	
#define			VBUS_OVP_FLAG					0x40	

#define		REG_CHARGER_STATUS			0x41
#define			CHARGER_INIT					0x01	
#define			IN_WAKEUP_STATE					0x02	
#define			IN_CC_STATE						0x04	
#define			IN_CV_STATE						0x08	
#define			CHARGE_FULL_STATE				0x10	
#define			WK_TIMER_FLAG					0x20	
#define			CC_TIMER_FLAG					0x40	

#define		REG_THM_STATUS				0x42
#define			THM_T1_STATE					0x01	
#define			THM_T12_STATE					0x02	
#define			THM_T23_STATE					0x04	
#define			THM_T34_STATE					0x08	
#define			THM_T45_STATE					0x10	
#define			THM_T5_STATE					0x20	
#define			INT_OTP_FLAG					0x40	



enum seaelf_thermal {
		THM_DISABLE = 0,
        THM_UNDER_T1 = 1,
        THM_RANGE_T12,
        THM_RANGE_T23,
        THM_RANGE_T34,
        THM_RANGE_T45,
        THM_OVER_T5,
		THM_ITOT
};
enum charger_event_type{
	CONNECT_TYPE_NONE = 0,
	CONNECT_TYPE_USB,
	CONNECT_TYPE_AC,
};
enum charger_type_t {
	CHARGER_UNKNOWN = -1,
	CHARGER_BATTERY = 0,
	CHARGER_USB,
	CHARGER_AC,
};

#define seaelf_thermal_t \
        enum seaelf_thermal


struct seaelf_platform_data {
        int		max_charger_currentmA;
        int		max_charger_voltagemV;
        int		termination_currentmA;
		int		T34_charger_voltagemV;
		int		T45_charger_voltagemV;
		int		wakeup_voltagemV;
		int		wakeup_currentmA;
		int		recharge_voltagemV;
		int		min_vsys_voltagemV;
		int		vbus_limit_currentmA;
		int		max_cc_charge_time;
		int		max_wakeup_charge_time;
		bool	rthm_10k;	
		int     inpedance;
       
};

struct seaelf_charger_info {
		struct device                	*dev;
		struct i2c_client				*client;
		struct power_supply				usb;
		struct seaelf_platform_data 	pdata;
		struct mutex					msg_lock;
		struct delayed_work 			delay_work;
        
   
		struct work_struct 				usbdet_work;
		int								usb_det_pin;	

		bool					ilmt_found;
		bool					charger_changed;
		unsigned int			polling_invl;
        bool					vbus_ovp;
        bool					vbus_ok;
        bool					vbus_uvp;
        bool					vsys_ovp;
		bool					cc_timeout;
		bool					wak_timeout;
		bool					chg_full;
		bool					in_cc_state;
		bool					in_cv_state;
		bool					in_wakeup_state;
		bool					initial_state;
		seaelf_thermal_t		thermal_status;

		int32_t        chg_volt;
		int32_t        t34_cv;
		int32_t        t45_cv;
		int32_t        wakeup_volt;
		int32_t        eoc_current;
		int32_t        vbus_current;
		int32_t        rechg_hystersis;
		int32_t        charger_current;
		int32_t        wakeup_current;
		int32_t        safety_cc_timer;
		int32_t        safety_wk_timer;	
		
};

#define seaelf_charger_info_t \
		struct seaelf_charger_info

struct sprd_ext_ic_operations {
	int (*ic_init)(void);
	void (*charge_start_ext)(int);
	void (*charge_stop_ext)(void);
	int  (*get_charging_status)(void);
	
	
};

extern int seaelf_init(void);
extern void o2_start_ac_charge(void);
extern void o2_start_usb_charge(void);
extern void o2_stop_charge(void);
extern void o2_charger_start_type(int type);

extern struct seaelf_charger_info *charger_info;;

int seaelf_get_charging_status(struct seaelf_charger_info *charger);
extern void register_charger_event_callback(void *func_ptr);
extern int sprdbat_charger_status(void);

#endif
