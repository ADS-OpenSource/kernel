obj-$(CONFIG_NVT_OTP_SUPPORT) += nvt_otp.o

ifeq ($(CONFIG_NVT_IVOT_PLAT_NA51055), y)
nvt_otp_protect := na51055
else ifeq ($(CONFIG_NVT_IVOT_PLAT_NA51000), y)
nvt_otp_protect := na51000
else ifeq ($(CONFIG_NVT_IVOT_PLAT_NA51090), y)
nvt_otp_protect := na51090_a64
else ifeq ($(CONFIG_NVT_IVOT_PLAT_NA51102), y)
nvt_otp_protect := na51102_a64
else ifeq ($(CONFIG_NVT_IVOT_PLAT_NA51103), y)
ifeq ($(CONFIG_ARM64), y)
nvt_otp_protect := na51103_a64
else
nvt_otp_protect := na51103_a32
endif
else
nvt_otp_protect := na51068
endif

ifdef CONFIG_FUNCTION_TRACER
ORIG_CFLAGS := $(KBUILD_CFLAGS)
KBUILD_CFLAGS = $(subst $(CC_FLAGS_FTRACE),,$(ORIG_CFLAGS))
endif

nvt_otp-objs := $(nvt_otp_protect)/otp_protected.o_shipped otp_drv.o otp_main.o otp_platform.o otp_proc.o nvt-otp-dummy.o
