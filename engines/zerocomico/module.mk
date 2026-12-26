MODULE := engines/zerocomico

MODULE_OBJS = \
	zerocomico.o \
	console.o \
	anim_set.o \
	character.o \
	cutscene.o \
	interface.o \
	lucifer.o \
	savegame.o \
	script_commands.o \
	script_engine.o \
	world.o \
	metaengine.o \
	jfx_stream.o \
	jgf_image.o \
	text_stream.o \
	token_reader.o \
	video.o \
	sound/audio_manager.o \
	sound/sfx.o \
	sound/sound_driver.o \
	sound/speech.o \
	e3d/api.o \
	e3d/body.o \
	e3d/camera_light.o \
	e3d/display.o \
	e3d/hw_device.o \
	e3d/hw_device_opengl.o \
	e3d/hw_device_tinygl.o \
	e3d/material.o \
	e3d/math.o \
	e3d/mesh.o \
	e3d/physics.o \
	e3d/render.o \
	e3d/scene.o \
	e3d/tokenizer.o

# This module can be built as a plugin
ifeq ($(ENABLE_ZEROCOMICO), DYNAMIC_PLUGIN)
PLUGIN := 1
endif

# Include common rules
include $(srcdir)/rules.mk

# Detection objects
DETECT_OBJS += $(MODULE)/detection.o
