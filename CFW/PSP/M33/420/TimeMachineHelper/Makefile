.PHONY: all clean
PSPSDK=$(shell psp-config --pspsdk-path)
TM_FIRMWARE ?= $(notdir $(abspath $(CURDIR)/..))
ifneq ($(TM_FIRMWARE),420)
$(error 4.20 requires TM_FIRMWARE=420)
endif

TARGET = tmhlpr
OBJS = main.o

all: $(TARGET).prx
main.o: ../Rebootex/rebootex.h ../../../Common/target_reboot.h

INCDIR = ../Rebootex
CFLAGS = -std=c99 -Os -G0 -Wall -fno-pic -fshort-wchar -DTM_FIRMWARE=$(TM_FIRMWARE)
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)

BUILD_PRX = 1
PRX_EXPORTS = exports.exp
USE_KERNEL_LIBC=1
USE_KERNEL_LIBS=1
LIBDIR =
LDFLAGS = -nostartfiles
LIBS = -lpspsystemctrl_kernel
PSP_FW_VERSION = 660

include $(PSPSDK)/lib/build.mak

clean:
	rm -f *.o *.elf *.prx exports.o exports.c tmctrl.h cptbl.h
