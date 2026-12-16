#
# Makefile for the nvt platform of the linux kernel
#

ifdef CONFIG_ARM
obj-$(CONFIG_NVT_IVOT_PLAT_NA51000)			+= plat/reset.o
obj-$(CONFIG_NVT_IVOT_PLAT_NA51090)			+= plat/reset.o plat/nvt_mmcpinctl.o plat/chip_ver.o
obj-$(CONFIG_NVT_IVOT_PLAT_NA51102)			+= plat/reset.o plat/pll_preset.o plat/nvt_mmcpinctl.o nvt-sramctl.o plat/fastboot_preload.o
obj-$(CONFIG_NVT_IVOT_PLAT_NA51103)			+= plat/reset.o plat/nvt_mmcpinctl.o nvt-sramctl.o plat/chip_ver.o
else
obj-$(CONFIG_NVT_IVOT_PLAT_NA51000)			+=
obj-$(CONFIG_NVT_IVOT_PLAT_NA51090)			+= plat/reset.o plat/pll_preset.o plat/nvt_mmcpinctl.o nvt-sramctl.o plat/chip_ver.o
obj-$(CONFIG_NVT_IVOT_PLAT_NA51102)			+= plat/reset.o plat/pll_preset.o plat/nvt_mmcpinctl.o nvt-sramctl.o plat/fastboot_preload.o
obj-$(CONFIG_NVT_IVOT_PLAT_NA51103)			+= plat/reset.o plat/pll_preset.o plat/nvt_mmcpinctl.o nvt-sramctl.o plat/chip_ver.o
obj-$(CONFIG_NVT_SW_INT_CC)				+= plat/sw_int_cc.o
endif

obj-$(CONFIG_SUSPEND)					+= plat/pm.o
