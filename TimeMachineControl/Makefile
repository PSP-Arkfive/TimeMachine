PSPSDK=$(shell psp-config --pspsdk-path)
CFWSDK = $(PSPDEV)/share/psp-cfw-sdk
PY = $(shell which python3)

TARGET = tmctrl

OBJS = \
	main.o \
	flashemu.o \
	
all: cptbl.h $(TARGET).prx

cptbl.h:
	dd if=../Resources/cptbl.dat of=cptbl.dat bs=2048 conv=sync
	$(PY) $(CFWSDK)/build-tools/ciso/ciso.py -c 9 cptbl.dat cptbl.cso
	bin2c cptbl.cso cptbl.h cptbl
	rm cptbl.dat cptbl.cso

INCDIR = 
CFLAGS = -std=c99 -Os -G0 -Wall -fno-pic -fshort-wchar

CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)

BUILD_PRX = 1
PRX_EXPORTS = exports.exp

USE_KERNEL_LIBC=1
USE_KERNEL_LIBS=1

LIBDIR = 
LDFLAGS = -nostartfiles
LIBS = -lcisoread -lmicrolz -lpspsystemctrl_kernel

PSP_FW_VERSION = 150

PSPSDK=$(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak

clean:
	rm -rf *.o *.elf *.prx exports.o exports.c cptbl.h