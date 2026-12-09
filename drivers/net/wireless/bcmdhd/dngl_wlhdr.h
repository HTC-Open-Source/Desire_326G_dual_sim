/*
 * Dongle WL Header definitions
 *
 * $Copyright Open Broadcom Corporation$
 *
 * $Id: dngl_wlhdr.h 464743 2014-03-25 21:04:32Z $
 */

#ifndef _dngl_wlhdr_h_
#define _dngl_wlhdr_h_

typedef struct wl_header {
    uint8   type;           
    uint8   version;        
	int8	rssi;			
	uint8	pad;			
} wl_header_t;

#define WL_HEADER_LEN   sizeof(wl_header_t)
#define WL_HEADER_TYPE  0
#define WL_HEADER_VER   1
#endif 
