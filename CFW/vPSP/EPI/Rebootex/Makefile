PSPSDK = $(shell psp-config --pspsdk-path)
PSPDEV = $(shell psp-config --pspdev-path)
PYTHON = $(shell which python3)
CFWSDK = $(PSPDEV)/share/psp-cfw-sdk

TARGET = rebootex.bin.gz

all: $(TARGET)

C_OBJS = main.o

CC = psp-gcc
LD = psp-ld
STRIP = psp-strip
OBJCOPY = psp-objcopy
LINKFILE = $(CFWSDK)/build-tools/bootloadex.l
INCDIR = $(PSPSDK)/include
CFLAGS = -std=c99 -Wall -Os -G0 -fno-pic $(addprefix -I, $(INCDIR))
LIBS = -L $(PSPSDK)/lib -lbootloadex -lansic


main.elf: $(C_OBJS)

$(TARGET): main.elf
	$(STRIP) -s $<
	$(OBJCOPY) -O binary $< $(patsubst %.gz,%,$(TARGET))
	$(PYTHON) $(CFWSDK)/build-tools/gz/gz.py $(patsubst %.gz,%,$(TARGET)) $@
	bin2c $@ payload.h rebootex
	@echo GET $@

clean:
	$(Q)rm -rf *~ *.s *.o *.elf *.bin payload.h $(TARGET) $(EXTRA_CLEAN)

include $(CFWSDK)/build-tools/beauty_bin.mak
