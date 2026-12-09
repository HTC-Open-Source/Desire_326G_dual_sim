/*
 * Definitions for nl80211 vendor command/event access to host driver
 *
 * $Copyright Open Broadcom Corporation$
 *
 * $Id: brcm_nl80211.h 487126 2014-06-24 23:06:12Z $
 *
 */

#ifndef _brcm_nl80211_h_
#define _brcm_nl80211_h_

#define OUI_BRCM  0x001018

enum wl_vendor_subcmd {
	BRCM_VENDOR_SCMD_UNSPEC,
	BRCM_VENDOR_SCMD_PRIV_STR
};

struct bcm_nlmsg_hdr {
	uint cmd;	
	uint len;	
	uint offset;	
	uint set;	
	uint magic;	
};

enum bcmnl_attrs {
	BCM_NLATTR_UNSPEC,

	BCM_NLATTR_LEN,
	BCM_NLATTR_DATA,

	__BCM_NLATTR_AFTER_LAST,
	BCM_NLATTR_MAX = __BCM_NLATTR_AFTER_LAST - 1
};

struct nl_prv_data {
	int err;			
	void *data;			
	uint len;			
	struct bcm_nlmsg_hdr *nlioc;	
};

#endif 
