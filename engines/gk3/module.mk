MODULE := engines/gk3

MODULE_OBJS = \
	gk3.o \
	console.o \
	metaengine.o \
	reg_exp.o \
	resources/barn_file.o \
	resources/barn_resource.o \
	resources/barn_section.o \
	resources/barn_section_set.o \
	resources/data_source.o \
	resources/file_view.o \
	resources/memory_span.o

# This module can be built as a plugin
ifeq ($(ENABLE_GK3), DYNAMIC_PLUGIN)
PLUGIN := 1
endif

# Include common rules
include $(srcdir)/rules.mk

# Detection objects
DETECT_OBJS += $(MODULE)/detection.o
