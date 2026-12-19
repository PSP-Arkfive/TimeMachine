PSPSDK = $(shell psp-config --pspsdk-path)
PSPDEV = $(shell psp-config --pspdev-path)
PYTHON = $(shell which python3)
CFWSDK = $(PSPDEV)/share/psp-cfw-sdk
TM_FIRMWARE ?= $(notdir $(abspath $(CURDIR)/..))
ifneq ($(TM_FIRMWARE),$(notdir $(abspath $(CURDIR)/..)))
$(error This target requires TM_FIRMWARE=$(notdir $(abspath $(CURDIR)/..)))
endif
ifeq (,$(filter $(TM_FIRMWARE),420 421))
$(error This target requires TM_FIRMWARE=420 or 421)
endif

TARGET = reboot.bin.gz
all: $(TARGET)

C_OBJS = main.o
CC = psp-gcc
LD = psp-ld
STRIP = psp-strip
OBJCOPY = psp-objcopy
LINKFILE = $(CFWSDK)/build-tools/bootloadex.l
BOOTLOADEX_INCLUDE ?= $(PSPSDK)/include
BOOTLOADEX_LIB ?= $(PSPSDK)/lib/libbootloadex.a
INCDIR = $(BOOTLOADEX_INCLUDE) $(PSPSDK)/include $(PSPSDK)/include/iplsdk
CFLAGS = -std=c99 -Wall -Os -G0 -fno-pic -DTM_FIRMWARE=$(TM_FIRMWARE) $(addprefix -I, $(INCDIR))
LIBS = -L $(PSPSDK)/lib -liplsdk -lansic

ifdef DEBUG
CFLAGS += -DDEBUG=$(DEBUG)
LIBS += -lcolordebugger
endif

main.elf: $(C_OBJS) $(BOOTLOADEX_LIB)

$(TARGET): main.elf
	$(STRIP) -s $<
	$(OBJCOPY) -O binary $< $(patsubst %.gz,%,$(TARGET))
	$(PYTHON) $(CFWSDK)/build-tools/gz/gz.py $(patsubst %.gz,%,$(TARGET)) $@
	bin2c $@ rebootex.h rebootex
	@echo GET $@

clean:
	rm -f *~ *.s *.o *.elf reboot.bin reboot.bin.gz rebootex.h

include $(CFWSDK)/build-tools/beauty_bin.mak
