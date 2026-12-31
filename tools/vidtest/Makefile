EE_BIN = vidtest.elf
EE_OBJS = main.o io.o engsnd_irx.o engsnd_x_irx.o freesd_irx.o fileXio_irx.o ps2hdd_irx.o ps2fs_irx.o
EE_LIBS = -lfileXio -ldraw -lgraph -ldma -lpacket -lmpeg -ldebug -lcdvd -lpatches -lc -lkernel
EE_CFLAGS += -O2 -I../../engine/include $(EXTRA)
all: $(EE_BIN)
clean:
	rm -f $(EE_BIN) $(EE_OBJS)
io.o: ../../engine/platform/ps2/io.c
	$(EE_CC) $(EE_CFLAGS) $(EE_INCS) -c $< -o $@
../audiotest/iop/engsnd.irx: ../audiotest/iop/engsnd.c ../audiotest/iop/imports.lst ../audiotest/iop/irx_imports.h
	$(MAKE) -C ../audiotest/iop all
../hwaudio/build/iop/engsnd.irx: ../audiotest/iop/engsnd.c ../audiotest/iop/imports.lst ../audiotest/iop/irx_imports.h
	$(MAKE) -C ../hwaudio build/iop/engsnd.irx
engsnd_irx.c: ../audiotest/iop/engsnd.irx
	$(PS2SDK)/bin/bin2c $< $@ engsnd_irx
engsnd_x_irx.c: ../hwaudio/build/iop/engsnd.irx
	$(PS2SDK)/bin/bin2c $< $@ engsnd_x_irx
%_irx.c: $(PS2SDK)/iop/irx/%.irx
	$(PS2SDK)/bin/bin2c $< $@ $*_irx
%.o: %.c
	$(EE_CC) $(EE_CFLAGS) $(EE_INCS) -c $< -o $@
include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
