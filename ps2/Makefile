# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
# make            compiles portage.elf; the program displays the date of its compilation, or a number: make VERSION=1.0
# PS2DEV: the folder of the kit (https://github.com/ps2dev/ps2dev), in the environment or in local.mk, next to this file.
# On Windows, its programs need the 32-bit DLLs of MSYS2 (local.mk can add them to the PATH).
-include local.mk
ifndef PS2DEV
$(error PS2DEV: the folder of the PS2 kit is unknown, see ps2/Makefile)
endif
PS2SDK := $(PS2DEV)/ps2sdk

EXE := $(if $(filter Windows_NT,$(OS)),.exe)
CC := $(PS2DEV)/ee/bin/mips64r5900el-ps2-elf-gcc$(EXE)
STRIP := $(PS2DEV)/ee/bin/mips64r5900el-ps2-elf-strip$(EXE)
DVP := $(PS2DEV)/dvp/bin/dvp-as$(EXE)
IOP := $(PS2DEV)/iop/bin/mipsel-none-elf
OBJ := obj
# "autre" if the last program displays another number, or a number instead of a date: it is then linked again
AUTRE := $(if $(shell grep -x 'const char version\[\] = "$(or $(subst .,\.,$(VERSION)),20..-..-.. ..:..)";' $(OBJ)/version.c 2>/dev/null),,autre)
VERSION ?= $(shell date -u '+%Y-%m-%d %H:%M')
# temporary folder of gcc (otherwise it goes for C:/WINDOWS)
export TMP := $(shell cygpath -m "$(CURDIR)" 2>/dev/null || echo "$(CURDIR)")/$(OBJ)
export TEMP := $(TMP)

CFLAGS := -D_EE -O2 -G0 -std=gnu11 -Wall -Wdouble-promotion -fsingle-precision-constant -ffast-math -g \
          -I$(PS2SDK)/ee/include -I$(PS2SDK)/common/include -Isrc $(EN_PLUS)
LDFLAGS := -T$(PS2SDK)/ee/startup/linkfile -Wl,-e,entree -L$(PS2SDK)/ee/lib -Wl,-zmax-page-size=128 -Wl,--no-warn-mismatch \
           -Wl,--wrap=printf,--wrap=puts,--wrap=putchar
LIBS := -lmpeg -lgraph -ldma -ldebug -laudsrv -lpatches -lpad -lmc -lcdvd -lm -lc -lkernel

SRC := $(wildcard src/*.c)
VU := $(wildcard vu/*.vsm)
IRX := audsrv libsd bdm bdmfs_fatfs usbd usbmass_bd mx4sio_bd sio2man padman mcman mcserv
NOS_IRX := $(patsubst iop/%.c,%,$(wildcard iop/*.c))    # ours, for the I/O processor too
OBJS := $(SRC:src/%.c=$(OBJ)/%.o) $(VU:vu/%.vsm=$(OBJ)/%.vo) $(IRX:%=$(OBJ)/%_irx.o) $(NOS_IRX:%=$(OBJ)/%_irx.o)

all: $(OBJ)/portage.elf

$(OBJ)/portage.elf: $(OBJ)/portage_debug.elf
	$(STRIP) --strip-all $< -o $@

$(OBJ)/portage_debug.elf: $(OBJ)/version.c $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) $^ -o $@ $(LIBS)

$(OBJ)/version.c: $(OBJS) $(AUTRE)
	echo 'const char version[] = "$(VERSION)";' > $@

$(OBJ)/%.o: src/%.c $(wildcard src/*.h) Makefile | $(OBJ)
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJ)/%.vo: vu/%.vsm | $(OBJ)
	$(DVP) $< -o $@

$(OBJ)/%.irx: iop/%.c Makefile | $(OBJ)
	$(IOP)-gcc$(EXE) -D_IOP -fno-builtin -G0 -Os -std=gnu11 -Wall -msoft-float -mno-explicit-relocs -fno-toplevel-reorder \
	    -I$(PS2SDK)/iop/include -I$(PS2SDK)/common/include -c $< -o $(OBJ)/$*.io
	$(IOP)-gcc$(EXE) -T$(PS2SDK)/iop/startup/linkfile -nostdlib -dc -r $(OBJ)/$*.io -o $(OBJ)/$*.tmp
	$(IOP)-strip$(EXE) --strip-unneeded -R .pdr -R .comment -R .mdebug.abi32 -R .gnu.attributes $(OBJ)/$*.tmp
	$(PS2SDK)/bin/srxfixup$(EXE) --rb --irx1 --allow-zero-text -o $@ $(OBJ)/$*.tmp

$(NOS_IRX:%=$(OBJ)/%_irx.o): $(OBJ)/%_irx.o: $(OBJ)/%.irx
	$(PS2SDK)/bin/bin2c$(EXE) $< $(OBJ)/$*_irx.c $*_irx
	$(CC) $(CFLAGS) -c $(OBJ)/$*_irx.c -o $@

$(OBJ)/%_irx.o: $(PS2SDK)/iop/irx/%.irx | $(OBJ)
	$(PS2SDK)/bin/bin2c$(EXE) $< $(OBJ)/$*_irx.c $*_irx
	$(CC) $(CFLAGS) -c $(OBJ)/$*_irx.c -o $@

$(OBJ):
	mkdir -p $@

clean:
	rm -rf $(OBJ)

.PHONY: all autre clean
