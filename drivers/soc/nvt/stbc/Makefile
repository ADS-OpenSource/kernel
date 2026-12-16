obj-$(CONFIG_NVT_STBC_SUPPORT) += nvt_stbc.o

ifdef CONFIG_FUNCTION_TRACER
ORIG_CFLAGS := $(KBUILD_CFLAGS)
KBUILD_CFLAGS = $(subst $(CC_FLAGS_FTRACE),,$(ORIG_CFLAGS))
endif

nvt_stbc-objs := stbc_drv.o stbc_main.o stbc_platform.o stbc_proc.o stbc.o
