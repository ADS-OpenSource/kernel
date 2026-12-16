#include <linux/module.h>
#include <linux/string.h>
#include <linux/kernel.h>
#include <linux/moduleparam.h>
#include <linux/platform_device.h>

//BSP/linux-kernel/drivers/pinctrl/novatek/ns02501/ns02501_pinmux_host.c
uint32_t nvt_get_chip_id(void){	return -ENOMEM;}
EXPORT_SYMBOL(nvt_get_chip_id);

//BSP/linux-kernel/drivers/soc/nvt/otp/ns02501_a32/otp_protected.o_shipped
unsigned int efuse_getPkgVersion(void){	return 0;}
EXPORT_SYMBOL(efuse_getPkgVersion);

//BSP/linux-kernel/drivers/soc/nvt/otp/ns02501_a32/otp_protected.o_shipped
unsigned int efuse_check_available_extend2(int param1, int param2, int param3){	return -ENOMEM;}
EXPORT_SYMBOL(efuse_check_available_extend2);

//BSP/linux-kernel/drivers/soc/nvt/otp/ns02501_a32/otp_protected.o_shipped
unsigned int efuse_check_available2(const char *name, int param){return -ENOMEM;}
EXPORT_SYMBOL(efuse_check_available2);

//BSP/linux-kernel/drivers/soc/nvt/otp/ns02501_a32/otp_protected.o_shipped
unsigned int efuse_readParamOps(int param, unsigned short *data){return -ENOMEM;}
EXPORT_SYMBOL(efuse_readParamOps);

//BSP/linux-kernel/drivers/pinctrl/novatek/pinctrl-nvt-plat.c
int nvt_pinmux_capture(int *pinmux_config, int count){return 0;}
EXPORT_SYMBOL(nvt_pinmux_capture);

//BSP/linux-kernel/drivers/pinctrl/novatek/pinctrl-nvt-plat.c
int nvt_pinmux_update(int *pinmux_config, int count){return 0;}
EXPORT_SYMBOL(nvt_pinmux_update);

//BSP/linux-kernel/drivers/pinctrl/novatek/ns02501/ns02501_pinmux_host.c
int top_i2c_pad_bit_get(int i2c_id, unsigned long *p_addr,  unsigned int *start_bit, unsigned int *end_bit,  unsigned int *p_val){return 0;}
EXPORT_SYMBOL(top_i2c_pad_bit_get);

//BSP/linux-kernel/drivers/pinctrl/novatek/ns02501/ns02501_pinmux_host.c
int top_i2c_func_bit_get(int i2c_id, unsigned long *p_addr,  unsigned int *start_bit, unsigned int *end_bit,  unsigned int *p_val){return 0;}
EXPORT_SYMBOL(top_i2c_func_bit_get);

//BSP/linux-kernel/drivers/pinctrl/novatek/ns02501/ns02501_pinmux_host.c
int top_senmisc_func_bit_get(int senmisc_id, unsigned long *p_addr,  unsigned int *start_bit, unsigned int *end_bit,  unsigned int *p_val){return 0;}
EXPORT_SYMBOL(top_senmisc_func_bit_get);

//BSP/linux-kernel/drivers/pinctrl/novatek/ns02501/ns02501_pinmux_host.c
int top_senmisc_en_bit_get(int senmisc_id, unsigned long *p_addr,  unsigned int *start_bit, unsigned int *end_bit,  unsigned int *p_val){return 0;}
EXPORT_SYMBOL(top_senmisc_en_bit_get);

//BSP/linux-kernel/drivers/pinctrl/novatek/ns02501/ns02501_pinmux_host.c
int top_i2c_en_bit_get(int i2c_id, unsigned long *p_addr,  unsigned int *start_bit, unsigned int *end_bit,  unsigned int *p_val){return 0;}
EXPORT_SYMBOL(top_i2c_en_bit_get);

//BSP/linux-kernel/drivers/i2c/busses/i2c-nvt.c
int nvtim_i2c_dump_reg_busclk(int nr, unsigned long *p_addr, unsigned int *p_val){return 0;}
EXPORT_SYMBOL(nvtim_i2c_dump_reg_busclk);

//BSP/linux-kernel/drivers/pinctrl/novatek/pinctrl-nvt-plat.c
int pinmux_set_config(int id, int pinmux){return 0;}
EXPORT_SYMBOL(pinmux_set_config);

//BSP/linux-kernel/drivers/pinctrl/novatek/ns02501/ns02501_pinmux_host.c
int pinmux_get_dispmode(int id){return 0;}
EXPORT_SYMBOL(pinmux_get_dispmode);

//BSP/linux-kernel/drivers/pinctrl/novatek/ns02501/ns02501_pad_host.c
int pad_set_power(int *pad_power){return -1;}
EXPORT_SYMBOL(pad_set_power);
