obj-$(CONFIG_COMMON_CLK_NVT)		+= nvt-clk.o nvt-clk-provider.o
obj-$(CONFIG_COMMON_CLK_NVT_EP)		+= nvt-clk-ep.o
obj-y					+= nvt-clk-dbg.o
ifeq ($(CONFIG_NVT_IVOT_PLAT_NS02201),y)
obj-y += ns02201/pll.o_shipped
endif
obj-$(CONFIG_COMMON_CLK_NA51055)        += nvt-im-clk-fr.o na51055-clk.o na51055/pll.o_shipped
