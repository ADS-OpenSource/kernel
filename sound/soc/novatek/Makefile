ifneq ($(CONFIG_SND_SOC_NVT),)
snd-soc-nvt-embd-r-objs	:= na51102_soc_embd_r.o eac.o
snd-soc-nvt-embd-p-objs	:= na51102_soc_embd_p.o eac.o
snd-soc-nvt-embd-l-objs	:= na51102_soc_embd_l.o eac.o
snd-soc-nvt-plat-r-objs	:= na51102_soc_plat_r.o dai.o eac.o
snd-soc-nvt-plat-p-objs	:= na51102_soc_plat_p.o dai.o eac.o
snd-soc-nvt-plat-l-objs	:= na51102_soc_plat_l.o dai.o eac.o
endif
snd-soc-nvt-objs    := nvt_soc_machine.o

obj-$(CONFIG_SND_SOC_NVT) += snd-soc-nvt.o snd-soc-nvt-plat-r.o snd-soc-nvt-plat-p.o snd-soc-nvt-plat-l.o snd-soc-nvt-embd-r.o snd-soc-nvt-embd-p.o snd-soc-nvt-embd-l.o