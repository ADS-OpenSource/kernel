ccflags-y += -I$(src)
ccflags-y += -I$(src)/nvt_mmc_delay_chain

obj-$(CONFIG_MMC_NVT) += nvt-mmc.o
nvt-mmc-objs := nvt_sdmmc_drv.o \
        nvt_mmc.o \
        nvt_mmchost.o \
        nvt_mmc_export.o \
        nvt_mmc_delay_chain/nvt_mmc_delay_chain.o

nvt-mmc-$(CONFIG_MMC_NVT_TEST) += nvt_mmc_test.o
		
obj-$(CONFIG_MMC_NVT_FB) += nvt-mmc-fb.o
nvt-mmc-fb-objs := nvt_emmc_fb_drv.o \
           nvt_mmc_fb.o \
           nvt_mmchost_fb.o \
           nvt_mmc_delay_chain/nvt_mmc_delay_chain_fb.o

obj-$(CONFIG_MMC_NA51055) += mmc_na51055.o
mmc_na51055-objs := na51055_mmc.o \
            na51055_mmchost.o