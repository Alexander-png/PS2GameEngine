EE_BIN = AUDIO.ELF
EE_OBJS = main.o driver_irx.o reset_irx.o
EE_LIBS = -ldebug -lpatches
EE_LDFLAGS += -s
all: $(EE_BIN)
driver_irx.c: $(PS2SDK)/iop/irx/freesd.irx
	$(PS2SDK)/bin/bin2c $< $@ driver
reset_irx.c: iop/reset.irx
	$(PS2SDK)/bin/bin2c $< $@ reset
include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal

iop/reset.irx: iop/reset.c iop/imports.lst iop/irx_imports.h iop/Makefile
	$(MAKE) -C iop
