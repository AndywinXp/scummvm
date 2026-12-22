MODULE := engines/gk3

MODULE_OBJS = \
	gk3.o \
	console.o \
	metaengine.o \
	reg_exp.o \
	base/base64.o \
	base/broadcast_target.o \
	base/broadcast_target_list.o \
	base/byte_lerp.o \
	base/callback.o \
	base/callback_mgr.o \
	base/color_lerp.o \
	base/event_handler.o \
	base/event_handler_list.o \
	base/g_notify_target.o \
	base/g_notify_target_list.o \
	base/generic_timer.o \
	base/generic_timer_array.o \
	base/local_timer.o \
	base/matrix3x2.o \
	base/matrix4x3.o \
	base/multilink.o \
	base/notify.o \
	base/observer.o \
	base/ptr_array.o \
	base/quaternion.o \
	base/rect.o \
	base/rect_list.o \
	base/safe_ptr_list.o \
	base/string_convert.o \
	base/string_tokenizer.o \
	base/subject.o \
	base/timer.o \
	base/vec2.o \
	base/vec3.o \
	base/vec4.o \
	base/vector3.o \
	config/config_file.o \
	config/config_parser.o \
	config/config_scanner.o \
	config/g_config_file.o \
	config/g_field_parser.o \
	config/persist_config_file.o \
	config/static_config.o \
	dev/executable_journal.o \
	engine/engine_bitmaps.o \
	engine/engine_errors.o \
	engine/engine_memory.o \
	engine/engine_resources.o \
	engine/engine_screen.o \
	engine/engine_strings.o \
	engine/g_render_options.o \
	events/action_event.o \
	events/cursor_time_event.o \
	events/event1029.o \
	events/event1030.o \
	events/game_event.o \
	events/layer_event.o \
	events/screen_size_changed_data.o \
	events/screen_size_changed_event.o \
	graphics/blinker.o \
	graphics/bmp24_reader.o \
	graphics/bmp8_reader.o \
	graphics/display_config.o \
	graphics/g_auto_bitmap8.o \
	graphics/g_bitmap8.o \
	graphics/g_resource.o \
	graphics/g_surface.o \
	graphics/image_reader.o \
	graphics/image_reader_proxy.o \
	graphics/image_writer.o \
	graphics/image_writer_proxy.o \
	graphics/mn16_reader.o \
	graphics/mn24_reader.o \
	graphics/mul_reader_v1.o \
	graphics/mul_reader_v2.o \
	graphics/pixel_utils.o \
	graphics/png_reader.o \
	graphics/png_writer.o \
	graphics/soft_light_tables.o \
	graphics/soft_multiply_tables.o \
	graphics/surface_blend_processor.o \
	graphics/surface_rect_processor.o \
	graphics/surface_tint_processor.o \
	host/registry.o \
	interface/app.o \
	interface/control_list.o \
	interface/interface_mgr.o \
	interface/parent_control.o \
	persist/class_info.o \
	persist/persist.o \
	persist/persist_binary_reader.o \
	persist/persist_binary_writer.o \
	persist/persist_load_db.o \
	persist/persist_progress.o \
	persist/persist_reader.o \
	persist/persist_references.o \
	persist/persist_save_db.o \
	persist/persist_scope.o \
	persist/persist_text_reader.o \
	persist/persist_text_writer.o \
	persist/persist_writer.o \
	persist/save_load_reporter.o \
	resources/barn_file.o \
	resources/barn_file_mgr.o \
	resources/barn_resource.o \
	resources/barn_section.o \
	resources/barn_section_set.o \
	resources/data_source.o \
	resources/file_mgr.o \
	resources/file_view.o \
	resources/file_view_holder.o \
	resources/g_deflate_stream.o \
	resources/g_file_mgr.o \
	resources/g_inflate_stream.o \
	resources/g_output_stream.o \
	resources/g_simple_file_mgr.o \
	resources/g_stream.o \
	resources/g_writer.o \
	resources/memory_span.o \
	resources/path_file_mgr.o \
	resources/save_game_stream.o

# This module can be built as a plugin
ifeq ($(ENABLE_GK3), DYNAMIC_PLUGIN)
PLUGIN := 1
endif

# Include common rules
include $(srcdir)/rules.mk

# Detection objects
DETECT_OBJS += $(MODULE)/detection.o
