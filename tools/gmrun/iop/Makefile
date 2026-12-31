IOP_BIN = englog.irx
IOP_OBJS = englog.o imports.o
include $(PS2SDK)/Defs.make
include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.iopglobal
.DEFAULT_GOAL := all
all: $(IOP_BIN)
clean:
	rm -rf $(IOP_BIN) *.elf obj
obj/englog.o: ../englog.h irx_imports.h
obj/imports.o: irx_imports.h
