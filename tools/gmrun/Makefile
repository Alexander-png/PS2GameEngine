# gmrun: generic runner for converted GameMaker games.  make GEN=<dir with converter output> [EXTRA=-DHDD_BOOT ...]
ENG = ../../engine
GEN ?= ../../converter/out/gen_undertale
EE_BIN = gmrun.elf
GENC = $(sort $(wildcard $(GEN)/gm_code_*.c))
EE_OBJS = main.o room.o io.o gfx.o log.o input.o gml_core.o gml_inst.o gml_lib.o gml_file.o gml_coll.o gml_draw.o \
          gm_tables.o gm_objects.o gm_rooms.o gm_sprites.o $(patsubst $(GEN)/%.c,%.o,$(GENC)) fileXio_irx.o ps2hdd_irx.o ps2fs_irx.o \
          gml_audio.o gm_sounds.o audio.o freesd_irx.o engsnd_x_irx.o englog.o englog_irx.o
EE_LIBS = -lfileXio -lpad -ldraw -lgraph -ldma -lpacket -ldebug -lcdvd -lpatches -lm -lc -lkernel
EE_CFLAGS += -O2 -G0 -DGM_REAL_FLOAT -fsingle-precision-constant -I$(ENG)/include -I$(GEN) $(EXTRA)
# Separate objects prevent an incremental build from leaking host I/O into BOOT.ELF.
ifeq ($(DEVLINK),1)
EE_BIN = gmrun-dev.elf
ifneq ($(FLOWEY_PROFILE),1)
all: DEV.ELF
DEV.ELF: $(EE_BIN)
	$(EE_STRIP) -o $@ $<
endif
EE_OBJS := $(filter-out main.o gfx.o log.o,$(EE_OBJS)) dev-main.o dev-gfx.o dev-log.o devlink.o
dev-main.o: main.c englog.h devlink.h
dev-gfx.o: $(ENG)/platform/ps2/gfx.c devlink.h
dev-log.o: $(ENG)/core/log.c devlink.h
devlink.o: devlink.c devlink.h
dev-main.o dev-gfx.o dev-log.o devlink.o:
	$(EE_CC) $(EE_CFLAGS) $(EE_INCS) -DHDD_BOOT -DGM_DEVLINK -c $< -o $@
endif
# Keep profiling isolated from both production targets, including incremental builds.
ifeq ($(FLOWEY_PROFILE),1)
PROFILE_NAME := flowey$(if $(filter 1,$(DEVLINK)),-dev)
EE_BIN := $(PROFILE_NAME).elf
EE_OBJS := $(filter-out main.o dev-main.o gml_inst.o,$(EE_OBJS)) $(PROFILE_NAME)-main.o profile-inst.o
$(PROFILE_NAME)-main.o: main.c englog.h devlink.h flowey_profile.h
	$(EE_CC) $(EE_CFLAGS) $(EE_INCS) -DHDD_BOOT -DGM_PROFILE -DFLOWEY_PROFILE $(if $(filter 1,$(DEVLINK)),-DGM_DEVLINK) -c $< -o $@
else ifneq ($(filter -DGM_PROFILE -DGM_PROFILE=%,$(EXTRA)),)
EE_OBJS := $(filter-out gml_inst.o,$(EE_OBJS)) profile-inst.o
endif
profile-inst.o: $(ENG)/core/gml_inst.c
	$(EE_CC) $(EE_CFLAGS) $(EE_INCS) -DGM_PROFILE -c $< -o $@
.DEFAULT_GOAL := all
all: $(EE_BIN)
clean:
	rm -f $(EE_BIN) $(EE_OBJS) DEV.ELF gmrun-dev.elf dev-main.o dev-gfx.o dev-log.o devlink.o flowey.elf flowey-dev.elf flowey-main.o flowey-dev-main.o profile-inst.o fileXio_irx.c ps2hdd_irx.c ps2fs_irx.c freesd_irx.c
%.o: $(ENG)/core/%.c
	$(EE_CC) $(EE_CFLAGS) $(EE_INCS) -c $< -o $@
%.o: $(ENG)/platform/ps2/%.c
	$(EE_CC) $(EE_CFLAGS) $(EE_INCS) -c $< -o $@
gm_code_%.o: $(GEN)/gm_code_%.c
	$(EE_CC) $(EE_CFLAGS) -Os $(EE_INCS) -c $< -o $@
%.o: $(GEN)/%.c
	$(EE_CC) $(EE_CFLAGS) $(EE_INCS) -c $< -o $@
main.o englog.o: englog.h
gml_lib.o gml_coll.o gfx.o dev-gfx.o: $(ENG)/include/ge/trig.h
iop/englog.irx: iop/englog.c iop/irx_imports.h iop/imports.lst iop/Makefile englog.h
	$(MAKE) -C iop all
englog_irx.c: iop/englog.irx
	$(PS2SDK)/bin/bin2c $< $@ englog_irx
# Reuse the HDD (iomanX) variant. hwaudio owns its build and dependencies.
.PHONY: check-engsnd
../hwaudio/build/iop/engsnd.irx: check-engsnd
	$(MAKE) -C ../hwaudio build/iop/engsnd.irx
engsnd_x_irx.c: ../hwaudio/build/iop/engsnd.irx
	$(PS2SDK)/bin/bin2c $< $@ engsnd_x_irx
%_irx.c: $(PS2SDK)/iop/irx/%.irx
	$(PS2SDK)/bin/bin2c $< $@ $*_irx
%.o: %.c
	$(EE_CC) $(EE_CFLAGS) $(EE_INCS) -c $< -o $@
include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
