/**
    NVT OTP PROC header

    @file       nvt_otp_proc.h
    @ingroup
    @note
    Copyright   Novatek Microelectronics Corp. 2021.  All rights reserved.

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 2 as
    published by the Free Software Foundation.
*/

#ifndef __SOC_NVT_OTP_PROC_H
#define __SOC_NVT_OTP_PROC_H


#define NVTOTP_IOC_MAGIC       'o'


typedef struct {
	unsigned int h;
	unsigned int l;
} NVTOTP_IOARG_GET_UNIQUE_ID;

typedef struct {
	unsigned int key_index;
	unsigned char pKey[16];
} NVTOTP_IOARG_RW_KEY;

typedef struct {
	unsigned int key_index;
} NVTOTP_IOARG_READ_KEY_LOCK;

typedef struct {
	unsigned int key_index;
	unsigned int result;
} NVTOTP_IOARG_IS_KEY_PROGRAMMED;

typedef struct {
	unsigned int key_index;
	unsigned int result;
} NVTOTP_IOARG_IS_KEY_READ_LOCK;

#define NVTOTP_IOCMD_GET_UNIQUE_ID		_IOWR(NVTOTP_IOC_MAGIC, 1, NVTOTP_IOARG_GET_UNIQUE_ID)
#define NVTOTP_IOCMD_WRITE_KEY			_IOWR(NVTOTP_IOC_MAGIC, 2, NVTOTP_IOARG_RW_KEY)
#define NVTOTP_IOCMD_READ_KEY			_IOWR(NVTOTP_IOC_MAGIC, 3, NVTOTP_IOARG_RW_KEY)
#define NVTOTP_IOCMD_READ_KEY_LOCK		_IOWR(NVTOTP_IOC_MAGIC, 4, NVTOTP_IOARG_READ_KEY_LOCK)
#define NVTOTP_IOCMD_IS_KEY_PROGRAMMED		_IOWR(NVTOTP_IOC_MAGIC, 5, NVTOTP_IOARG_IS_KEY_PROGRAMMED)
#define NVTOTP_IOCMD_IS_KEY_READ_LOCK		_IOWR(NVTOTP_IOC_MAGIC, 6, NVTOTP_IOARG_IS_KEY_READ_LOCK)




#endif
