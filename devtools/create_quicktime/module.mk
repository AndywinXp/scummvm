
ifdef USE_ZLIB

MODULE := devtools/create_quicktime

MODULE_OBJS := \
	create_quicktime.o

# Set the name of the executable
TOOL_EXECUTABLE := create_quicktime

TOOL_CFLAGS := $(ZLIB_CFLAGS)
TOOL_LIBS := $(ZLIB_LIBS)

# Include common rules
include $(srcdir)/rules.mk

# Rule to explicitly rebuild the resource pack from a folder of pictures and a manifest:
#   make quicktime.dat QUICKTIME_RESOURCES=<folder>
quicktime.dat: devtools/create_quicktime/create_quicktime$(EXEEXT)
	devtools/create_quicktime/create_quicktime$(EXEEXT) $(QUICKTIME_RESOURCES) $(srcdir)/dists/engine-data/quicktime.dat

.PHONY: quicktime.dat

endif
