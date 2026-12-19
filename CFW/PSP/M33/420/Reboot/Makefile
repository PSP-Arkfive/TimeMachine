PSPSDK=$(shell psp-config --pspsdk-path)
PROCOMMONDIR=../../Common
TM_FIRMWARE ?= $(notdir $(abspath $(CURDIR)/..))
ifneq ($(TM_FIRMWARE),$(notdir $(abspath $(CURDIR)/..)))
$(error This target requires TM_FIRMWARE=$(notdir $(abspath $(CURDIR)/..)))
endif
ifeq (,$(filter $(TM_FIRMWARE),420 421))
$(error This target requires TM_FIRMWARE=420 or 421)
endif

TARGET = reboot
OBJS = main.o

all: $(TARGET).prx
main.o: ../Rebootex/rebootex.h ../../../Common/target_reboot.h

INCDIR = $(PROCOMMONDIR) ../Rebootex
CFLAGS = -std=c99 -Os -G0 -Wall -fno-pic -fshort-wchar -DTM_FIRMWARE=$(TM_FIRMWARE)
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)

BUILD_PRX = 1
PRX_EXPORTS = exports.exp
USE_KERNEL_LIBC=1
USE_KERNEL_LIBS=1
LIBDIR =
LDFLAGS = -nostartfiles
LIBS = -larkctrl -lpspsystemctrl_kernel
PSP_FW_VERSION = 661

include $(PSPSDK)/lib/build.mak
