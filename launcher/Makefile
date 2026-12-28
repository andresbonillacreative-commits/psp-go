TARGET = pspgo_modern_launcher
OBJS = \
	src/main.o \
	src/config/config.o \
	src/fs/fs_scanner.o \
	src/library/library.o \
	src/nav/navigation.o \
	src/ui/ui_renderer.o

INCDIR = src
CFLAGS = -O2 -G0 -Wall -Wextra -std=c99
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)

BUILD_PRX = 1
PSP_FW_VERSION = 661
LIBS = -lpspgu -lpspge -lpspdisplay -lpsppower

EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = PSP Go Modern Launcher v1.0

PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
