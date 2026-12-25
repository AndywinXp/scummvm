MODULE := engines/zerocomico

MODULE_OBJS = \
	zerocomico.o \
	console.o \
	metaengine.o \
	sound_driver.o \
	jfx_stream.o \
	jgf_image.o \
	text_stream.o \
	token_reader.o

# This module can be built as a plugin
ifeq ($(ENABLE_ZEROCOMICO), DYNAMIC_PLUGIN)
PLUGIN := 1
endif

# Include common rules
include $(srcdir)/rules.mk

# Detection objects
DETECT_OBJS += $(MODULE)/detection.o
