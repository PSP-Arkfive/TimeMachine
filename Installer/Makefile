PSPSDK=$(shell psp-config --pspsdk-path)
PSPDEV = $(shell psp-config --pspdev-path)
CFWSDK = $(PSPDEV)/share/psp-cfw-sdk

TARGET = tminstaller
OBJS = \
	crt0.o \
	extractFw.o \
	firmware420_zip.o \
	install150.o \
	installVita.o \
	main.o \


CFLAGS = -std=c99 -O0 -G0 -g -Wall -fshort-wchar -fno-pic -mno-check-zero-division
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS) -c


INCDIR = ./
LIBDIR = /usr/local/pspdev/psp/sdk/lib/

LDFLAGS = -nostartfiles
LIBS = -lvlfgui -lcolordebugger -lvlfgu -lpspkubridge -lpspsystemctrl_user -larkctrl -lvlflibc -lpspgum -lvlfutils -lpspdecrypt -lpsppsar -lpsppower -lz -lvlflibc
PSP_FW_VERSION = 660

EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Time Machine
PSP_EBOOT_ICON = ../Resources/ICON0.PNG
PSP_EBOOT_ICON1 = ../Resources/ICON1.PMF
PSP_EBOOT_PIC1 = ../Resources/PIC1.PNG
BUILD_PRX = 1
PSP_EF_AWARE=1

all: $(TARGET).prx

extractFw.o: menu_items.h psar_table.h cipl_package.h extract_archive.h updater.h firmware420_zip.h force-menu-build
firmware420_zip.o: firmware420_zip.h
EXTRA_CLEAN += firmware420_zip.o
.PHONY: force-menu-build
force-menu-build:
main.o: menu_items.h force-menu-build

include $(PSPSDK)/lib/build.mak
