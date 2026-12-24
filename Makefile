# Naruto: Shinobi Legends — initial devkitARM/libgba build.
ifeq ($(strip $(DEVKITARM)),)
$(error "DEVKITARM is not set. Install devkitPro/devkitARM.")
endif

TARGET   := shinobi_legends
BUILD    := build
SOURCES  := src
INCLUDES := include

ARCH     := -mthumb -mthumb-interwork
CFLAGS   := -g -Wall -O2 -mcpu=arm7tdmi -mtune=arm7tdmi $(ARCH)
CXXFLAGS := $(CFLAGS) -fno-rtti -fno-exceptions
ASFLAGS  := $(ARCH)
LDFLAGS  := -g $(ARCH)

LIBS     := -lgba

include $(DEVKITARM)/gba_rules
