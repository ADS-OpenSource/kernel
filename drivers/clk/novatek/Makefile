obj-$(CONFIG_COMMON_CLK_NA51090)	+= nvt-im-clk-fr.o na51090/na51090-clk.o
ifdef CONFIG_PCI
obj-$(CONFIG_COMMON_CLK_NA51090_EP)	+= na51090/na51090-clk-ep-common.o
else
obj-$(CONFIG_COMMON_CLK_NA51090_EP)	+= na51090/na51090-clk-ep.o
endif

ifdef CONFIG_FUNCTION_TRACER
ORIG_CFLAGS := $(KBUILD_CFLAGS)
KBUILD_CFLAGS = $(subst $(CC_FLAGS_FTRACE),,$(ORIG_CFLAGS))
endif

obj-$(CONFIG_COMMON_CLK_NA51103)	+= nvt-im-clk-fr.o nvt-clk.o
obj-$(CONFIG_COMMON_CLK_NA51102)	+= nvt-im-clk-fr.o nvt-clk.o na51102/pll.o_shipped
obj-y                               += nvt-clk-dbg.o