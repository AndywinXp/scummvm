/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/anim/anim_sequence.h"
#include "gk3/anim/anim_sequencer.h"
#include "gk3/anim/series_sequence.h"
#include "gk3/anim/strip_sequence.h"
#include "gk3/base/broadcast_target.h"
#include "gk3/base/callback.h"
#include "gk3/base/callback_mgr.h"
#include "gk3/base/event_handler.h"
#include "gk3/base/g_notify_target.h"
#include "gk3/base/g_notify_target_list.h"
#include "gk3/base/generic_timer.h"
#include "gk3/base/local_timer.h"
#include "gk3/base/multilink.h"
#include "gk3/base/observer.h"
#include "gk3/base/subject.h"
#include "gk3/base/timer.h"
#include "gk3/config/config_file.h"
#include "gk3/config/config_parser.h"
#include "gk3/config/g_config_file.h"
#include "gk3/config/static_config.h"
#include "gk3/dev/basic_constrainer.h"
#include "gk3/dev/camera_angle_gizmo.h"
#include "gk3/dev/console.h"
#include "gk3/dev/console_buffer.h"
#include "gk3/dev/console_command.h"
#include "gk3/dev/console_display.h"
#include "gk3/dev/constrainer.h"
#include "gk3/dev/debug_mgr.h"
#include "gk3/dev/dev_control.h"
#include "gk3/dev/dev_indicator.h"
#include "gk3/dev/frame_delay_graph.h"
#include "gk3/dev/gizmo.h"
#include "gk3/dev/gizmo_base.h"
#include "gk3/dev/global_light_gizmo.h"
#include "gk3/dev/kill_gizmo.h"
#include "gk3/dev/kill_indicator.h"
#include "gk3/dev/mini_console.h"
#include "gk3/dev/mini_console_command.h"
#include "gk3/dev/mini_console_display.h"
#include "gk3/dev/page_fault_graph.h"
#include "gk3/dev/position_gizmo.h"
#include "gk3/dev/primitive_mgr.h"
#include "gk3/dev/primitive_owner.h"
#include "gk3/dev/report_graph.h"
#include "gk3/dev/report_indicator.h"
#include "gk3/dev/report_mgr.h"
#include "gk3/dev/report_stream.h"
#include "gk3/dev/text_indicator.h"
#include "gk3/dev/viewport_indicator.h"
#include "gk3/dev/walker_boundary_gizmo.h"
#include "gk3/engine/g_cache_cookie.h"
#include "gk3/engine/g_pause_cookie.h"
#include "gk3/game/a_path_finder.h"
#include "gk3/game/action_data.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_face.h"
#include "gk3/game/actor_fidget.h"
#include "gk3/game/actor_lookit.h"
#include "gk3/game/actor_schedule.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/angel_scene.h"
#include "gk3/game/anim_base.h"
#include "gk3/game/anim_gas_prop.h"
#include "gk3/game/anim_node.h"
#include "gk3/game/anim_prop.h"
#include "gk3/game/anim_record.h"
#include "gk3/game/animator.h"
#include "gk3/game/auto_script.h"
#include "gk3/game/binocs_controller.h"
#include "gk3/game/binocs_layer.h"
#include "gk3/game/bridge_scene.h"
#include "gk3/game/bridge_viewport.h"
#include "gk3/game/c_script.h"
#include "gk3/game/camera.h"
#include "gk3/game/camera_angle.h"
#include "gk3/game/camera_angle_mgr.h"
#include "gk3/game/camera_angle_spec.h"
#include "gk3/game/camera_controller.h"
#include "gk3/game/camera_controller_popper.h"
#include "gk3/game/case_node.h"
#include "gk3/game/chess_scene.h"
#include "gk3/game/choose_walk_node.h"
#include "gk3/game/circle_scene.h"
#include "gk3/game/cleanup_script.h"
#include "gk3/game/clear_mood_node.h"
#include "gk3/game/collision.h"
#include "gk3/game/conversation.h"
#include "gk3/game/conversation_data.h"
#include "gk3/game/conversation_mgr.h"
#include "gk3/game/coordinate_device_scene.h"
#include "gk3/game/dialogue_line.h"
#include "gk3/game/dialogue_mgr.h"
#include "gk3/game/dialogue_seq.h"
#include "gk3/game/dlg_node.h"
#include "gk3/game/driving_hotspot.h"
#include "gk3/game/driving_layer.h"
#include "gk3/game/expression_node.h"
#include "gk3/game/finder_node.h"
#include "gk3/game/finder_stack.h"
#include "gk3/game/fingerprint_layer.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/game_state.h"
#include "gk3/game/generic_action.h"
#include "gk3/game/generic_action_fsm.h"
#include "gk3/game/generic_action_waiter.h"
#include "gk3/game/generic_fsm.h"
#include "gk3/game/generic_waiter.h"
#include "gk3/game/generic_waiter_action.h"
#include "gk3/game/generic_warper.h"
#include "gk3/game/generics.h"
#include "gk3/game/glance_node.h"
#include "gk3/game/glide_controller.h"
#include "gk3/game/goto_node.h"
#include "gk3/game/hdr_node.h"
#include "gk3/game/head_turn.h"
#include "gk3/game/holy_scene.h"
#include "gk3/game/if_node.h"
#include "gk3/game/inset.h"
#include "gk3/game/inset_data.h"
#include "gk3/game/inspect_glide_controller.h"
#include "gk3/game/label_node.h"
#include "gk3/game/langolier_scene.h"
#include "gk3/game/laser_scene.h"
#include "gk3/game/layer_closer.h"
#include "gk3/game/layer_opener.h"
#include "gk3/game/list_node.h"
#include "gk3/game/location_node.h"
#include "gk3/game/look_at_node.h"
#include "gk3/game/loop_node.h"
#include "gk3/game/math_node.h"
#include "gk3/game/model_object.h"
#include "gk3/game/new_idle_node.h"
#include "gk3/game/noun_list.h"
#include "gk3/game/noun_node.h"
#include "gk3/game/noun_object.h"
#include "gk3/game/nvc_index.h"
#include "gk3/game/one_of_node.h"
#include "gk3/game/path_follower.h"
#include "gk3/game/path_link.h"
#include "gk3/game/path_node.h"
#include "gk3/game/path_segment.h"
#include "gk3/game/path_walker.h"
#include "gk3/game/position.h"
#include "gk3/game/region_coll.h"
#include "gk3/game/reset_ipos_node.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/scene_load.h"
#include "gk3/game/score_mgr.h"
#include "gk3/game/scr_node.h"
#include "gk3/game/set_mood_node.h"
#include "gk3/game/sif_data.h"
#include "gk3/game/snd_track.h"
#include "gk3/game/sound_track_mgr.h"
#include "gk3/game/srep_rtti_base.h"
#include "gk3/game/stage.h"
#include "gk3/game/stage_callback.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/game/stage_timer.h"
#include "gk3/game/stop_look_at_node.h"
#include "gk3/game/topic_popup_callback.h"
#include "gk3/game/trigger.h"
#include "gk3/game/trigger_coll.h"
#include "gk3/game/turn_head_node.h"
#include "gk3/game/user_camera_controller.h"
#include "gk3/game/user_scene_controller.h"
#include "gk3/game/verb_chooser.h"
#include "gk3/game/verb_node.h"
#include "gk3/game/wait_node.h"
#include "gk3/game/walk_to_node.h"
#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/graphics/g_camera.h"
#include "gk3/graphics/g_mouse_painter.h"
#include "gk3/graphics/sprite_viewport.h"
#include "gk3/graphics/viewport.h"
#include "gk3/host/registry.h"
#include "gk3/interface/action_skipper.h"
#include "gk3/interface/advanced_graphics_options_bar.h"
#include "gk3/interface/advanced_options_bar.h"
#include "gk3/interface/alpha_fader.h"
#include "gk3/interface/animated_control.h"
#include "gk3/interface/app.h"
#include "gk3/interface/appearance_util.h"
#include "gk3/interface/background_control.h"
#include "gk3/interface/button.h"
#include "gk3/interface/camera_bar.h"
#include "gk3/interface/caption.h"
#include "gk3/interface/caption_mgr.h"
#include "gk3/interface/close_up_layer.h"
#include "gk3/interface/color_control.h"
#include "gk3/interface/config_controls_layer.h"
#include "gk3/interface/confirm_quit_layer.h"
#include "gk3/interface/control.h"
#include "gk3/interface/cursor.h"
#include "gk3/interface/cursor_mgr.h"
#include "gk3/interface/cursor_spec.h"
#include "gk3/interface/cycler_control.h"
#include "gk3/interface/death_layer.h"
#include "gk3/interface/fading_text_control.h"
#include "gk3/interface/fake_control.h"
#include "gk3/interface/finished_layer.h"
#include "gk3/interface/force_show_cursor.h"
#include "gk3/interface/game_help_layer.h"
#include "gk3/interface/game_help_text.h"
#include "gk3/interface/game_layer.h"
#include "gk3/interface/game_options_bar.h"
#include "gk3/interface/graphics_options_bar.h"
#include "gk3/interface/hands_off_control.h"
#include "gk3/interface/hide_cursor.h"
#include "gk3/interface/hold_button.h"
#include "gk3/interface/hook_control.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/inventory_layer.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/list_box.h"
#include "gk3/interface/list_item.h"
#include "gk3/interface/list_item_data.h"
#include "gk3/interface/load_game_layer.h"
#include "gk3/interface/load_save_layer.h"
#include "gk3/interface/locked_drag_util.h"
#include "gk3/interface/lsr_layer.h"
#include "gk3/interface/menu.h"
#include "gk3/interface/modal_message_layer.h"
#include "gk3/interface/mouse_trap.h"
#include "gk3/interface/move_resize_util.h"
#include "gk3/interface/movie_control.h"
#include "gk3/interface/movie_layer.h"
#include "gk3/interface/multi_line_edit_box.h"
#include "gk3/interface/options_bar.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/pause_cookie.h"
#include "gk3/interface/pause_layer.h"
#include "gk3/interface/plate.h"
#include "gk3/interface/private_bottom_layer.h"
#include "gk3/interface/rc_bar.h"
#include "gk3/interface/rc_bar_data.h"
#include "gk3/interface/rc_bar_popper.h"
#include "gk3/interface/save_game_edit_control.h"
#include "gk3/interface/save_game_layer.h"
#include "gk3/interface/scroll_bar.h"
#include "gk3/interface/scroll_target.h"
#include "gk3/interface/scroll_thumb.h"
#include "gk3/interface/selection_display_box.h"
#include "gk3/interface/single_line_edit_box.h"
#include "gk3/interface/sound_options_bar.h"
#include "gk3/interface/sprite_control.h"
#include "gk3/interface/stacked_hook_control.h"
#include "gk3/interface/text_box.h"
#include "gk3/interface/text_control.h"
#include "gk3/interface/thumbnail.h"
#include "gk3/interface/time_block_layer.h"
#include "gk3/interface/title_bar.h"
#include "gk3/interface/title_layer.h"
#include "gk3/interface/toggle_button.h"
#include "gk3/interface/tool_tip.h"
#include "gk3/interface/tool_tip_spec.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/resources/barn_file_mgr.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/resources/g_file_mgr.h"
#include "gk3/resources/g_simple_file_mgr.h"
#include "gk3/resources/path_file_mgr.h"
#include "gk3/sheep/sheep_engine.h"
#include "gk3/sheep/x_sheep_engine.h"
#include "gk3/sheep/x_sheep_machine.h"
#include "gk3/sheep/z_reporter.h"
#include "gk3/sidney/anagram_window.h"
#include "gk3/sidney/analyse_window.h"
#include "gk3/sidney/arcadia_edit_control.h"
#include "gk3/sidney/arcadia_input_box.h"
#include "gk3/sidney/arcadia_yes_no_box.h"
#include "gk3/sidney/auto_input_dialog.h"
#include "gk3/sidney/email_buttons.h"
#include "gk3/sidney/email_form.h"
#include "gk3/sidney/email_info.h"
#include "gk3/sidney/email_text.h"
#include "gk3/sidney/hermetical_symbols.h"
#include "gk3/sidney/id_maker.h"
#include "gk3/sidney/language_chooser.h"
#include "gk3/sidney/link_window.h"
#include "gk3/sidney/match_window.h"
#include "gk3/sidney/search_window.h"
#include "gk3/sidney/sidney_button.h"
#include "gk3/sidney/sidney_circle.h"
#include "gk3/sidney/sidney_content_node.h"
#include "gk3/sidney/sidney_content_node_image.h"
#include "gk3/sidney/sidney_content_node_list.h"
#include "gk3/sidney/sidney_content_node_p.h"
#include "gk3/sidney/sidney_content_node_text.h"
#include "gk3/sidney/sidney_content_window.h"
#include "gk3/sidney/sidney_control.h"
#include "gk3/sidney/sidney_email_file.h"
#include "gk3/sidney/sidney_email_screen.h"
#include "gk3/sidney/sidney_file.h"
#include "gk3/sidney/sidney_fingerprint_file.h"
#include "gk3/sidney/sidney_grid.h"
#include "gk3/sidney/sidney_hexagram.h"
#include "gk3/sidney/sidney_line.h"
#include "gk3/sidney/sidney_list_box.h"
#include "gk3/sidney/sidney_list_box_data.h"
#include "gk3/sidney/sidney_main_map.h"
#include "gk3/sidney/sidney_main_screen.h"
#include "gk3/sidney/sidney_make_id_screen.h"
#include "gk3/sidney/sidney_map_screen.h"
#include "gk3/sidney/sidney_menu.h"
#include "gk3/sidney/sidney_menu_name.h"
#include "gk3/sidney/sidney_message_box.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/sidney_point.h"
#include "gk3/sidney/sidney_primitive.h"
#include "gk3/sidney/sidney_scroll_map.h"
#include "gk3/sidney/sidney_search_edit_control.h"
#include "gk3/sidney/sidney_search_screen.h"
#include "gk3/sidney/sidney_serpent.h"
#include "gk3/sidney/sidney_square.h"
#include "gk3/sidney/sidney_status_message.h"
#include "gk3/sidney/sidney_sticky_button.h"
#include "gk3/sidney/sidney_suspects_screen.h"
#include "gk3/sidney/sidney_text_control.h"
#include "gk3/sidney/sidney_the_site.h"
#include "gk3/sidney/sidney_title_bar.h"
#include "gk3/sidney/sidney_translate_screen.h"
#include "gk3/sidney/sidney_window.h"
#include "gk3/sidney/solomon_layout.h"
#include "gk3/sidney/translate_window.h"
#include "gk3/sidney/zoom_window.h"
#include "gk3/sound/g_sound_mgr.h"
#include "gk3/sound/sound_track_pause_cookie.h"

namespace Gk3 {

Common::String InstanceRecord::toString() const {
	if (kind == kInstanceKindTransient)
		return Common::String();

	return Gk3Engine::toString(classInfo->getSerial()) + ":" + Gk3Engine::toString(instanceSerial);
}

ClassInfo::ClassInfo(const char *name, int32 version, int32 instanceSize, int32 saveOrder, CreateInstanceFunction createInstance, PersistCallbackFunction persistCallback, PersistStaticsFunction persistStatics, int32 parentCount, const char *const *parentNames) {
	_name = name;
	_version = version;
	_instanceSize = instanceSize;
	_nativeSize = instanceSize;
	_saveOrder = saveOrder;
	_hierarchyCount = -1;
	_createInstance = createInstance;
	_persistCallback = persistCallback;
	_persistStatics = persistStatics;
	_serial = g_engine->_nextClassInfoSerial++;
	_next = nullptr;
	_nextInstanceSerial = 1;
	_instanceMap = new InstanceMap();
	_containedRecords = nullptr;
	_containedRecordCount = 0;

	if (parentCount > 3) {
		warning("ClassInfo::ClassInfo(): class '%s' has %d parents, only 3 are kept", name, parentCount);
		parentCount = 3;
	}

	if (parentCount > 0 && parentNames == nullptr) {
		warning("ClassInfo::ClassInfo(): class '%s' has no parent array", name);
		parentCount = 0;
	}

	int32 count = 0;
	while (count < parentCount) {
		_parentNames[count] = parentNames[count];
		_parents[count] = nullptr;
		count++;
	}

	while (count < 3) {
		_parentNames[count] = nullptr;
		_parents[count] = nullptr;
		count++;
	}

	_parentsResolved = false;

	if (g_engine->_firstClassInfo) {
		g_engine->_lastClassInfo->_next = this;
		g_engine->_lastClassInfo = this;
	} else {
		g_engine->_lastClassInfo = this;
		g_engine->_firstClassInfo = this;
	}

	g_engine->_classInfoCount++;
	g_engine->_classInfoIndex.setVal(Common::String(name), this);
}

ClassInfo::~ClassInfo() {
	destroyInstanceMap();
}

void ClassInfo::destroyInstanceMap() {
	delete _instanceMap;
	_instanceMap = nullptr;
}

void ClassInfo::destroyAllInstanceMaps() {
	for (ClassInfo *info = g_engine->_firstClassInfo; info; info = info->_next)
		info->destroyInstanceMap();
}

void ClassInfo::destroyAll() {
	ClassInfo *info = g_engine->_firstClassInfo;

	while (info) {
		ClassInfo *next = info->_next;

		delete info;
		info = next;
	}

	g_engine->_firstClassInfo = nullptr;
	g_engine->_lastClassInfo = nullptr;
	g_engine->_classInfoCount = 0;
	g_engine->_nextClassInfoSerial = 1;
	g_engine->_classInfoIndex.clear();
}

ClassInfo *ClassInfo::findByName(const char *name) {
	return g_engine->_classInfoIndex.getValOrDefault(Common::String(name), nullptr);
}

void ClassInfo::registerObject(const char *className, void *instance) {
	ClassInfo *info = findByName(className);

	if (!info) {
		warning("ClassInfo::registerObject(): class '%s' is not registered", className);
		return;
	}

	info->registerInstance(instance);
}

void ClassInfo::registerDevObject(const char *className, void *instance) {
	if (Gk3Engine::isDeveloperMode())
		registerObject(className, instance);
}

void ClassInfo::unregisterObject(const char *className, void *instance) {
	ClassInfo *info = findByName(className);

	if (info)
		info->unregisterInstance(instance);
}

void *ClassInfo::allocateObject(size_t size, const char *className, int32 kind) {
	void *instance = ::operator new(size);
	ClassInfo *info = findByName(className);

	if (!info) {
		warning("ClassInfo::allocateObject(): class '%s' is not registered", className);
		return instance;
	}

	info->registerHeapInstance(instance, kind);
	return instance;
}

void *ClassInfo::allocateDevObject(size_t size, const char *className, int32 kind) {
	if (!Gk3Engine::isDeveloperMode())
		return ::operator new(size);

	return allocateObject(size, className, kind);
}

void ClassInfo::resolveParents() {
	if (_parentsResolved)
		return;

	_parentsResolved = true;

	for (int32 i = 0; i < 3; i++) {
		if (!_parentNames[i])
			continue;

		_parents[i] = findByName(_parentNames[i]);
		if (!_parents[i])
			warning("ClassInfo::resolveParents(): parent '%s' of class '%s' is not registered", _parentNames[i], _name);
	}
}

ClassInfo *ClassInfo::getParent(int32 index) {
	resolveParents();
	return _parents[index];
}

ClassInfo *ClassInfo::getFirst() {
	return g_engine->_firstClassInfo;
}

int32 ClassInfo::getClassCount() {
	return g_engine->_classInfoCount;
}

bool ClassInfo::isDerivedFrom(ClassInfo *other) {
	if (other == this)
		return true;

	resolveParents();

	for (int32 i = 0; i < 3 && _parents[i]; i++) {
		if (_parents[i]->isDerivedFrom(other))
			return true;
	}

	return false;
}

int32 ClassInfo::getHierarchyCount() {
	if (_hierarchyCount != -1)
		return _hierarchyCount;

	resolveParents();
	_hierarchyCount = 1;

	for (int32 i = 0; i < 3 && _parents[i]; i++)
		_hierarchyCount += _parents[i]->getHierarchyCount();

	return _hierarchyCount;
}

InstanceRecord *ClassInfo::registerInstance(void *instance) {
	if (!_instanceMap) {
		warning("ClassInfo::registerInstance(): the instance map of class '%s' was already destroyed", _name);
		return nullptr;
	}

	InstanceRecord value;
	value.classInfo = nullptr;
	value.instanceSerial = 0;
	value.kind = kInstanceKindDefault;

	Common::Pair<InstanceMap::iterator, bool> result = _instanceMap->insert(InstanceMap::value_type(instance, value));
	InstanceRecord *record = &result.first->second;
	if (!record->classInfo) {
		record->classInfo = this;
		record->instanceSerial = _nextInstanceSerial++;
	}

	return record;
}

InstanceRecord *ClassInfo::registerHeapInstance(void *instance, int32 kind) {
	InstanceRecord *record = registerInstance(instance);
	if (!record)
		return nullptr;

	record->kind = kind;
	return record;
}

void ClassInfo::unregisterInstance(void *instance) {
	if (!_instanceMap) {
		warning("ClassInfo::unregisterInstance(): the instance map of class '%s' was already destroyed", _name);
		return;
	}

	InstanceMap::iterator it = _instanceMap->find(instance);
	if (it != _instanceMap->end())
		_instanceMap->erase(it);
}

InstanceRecord *ClassInfo::findInstanceRecord(void *instance) {
	if (!_instanceMap) {
		warning("ClassInfo::findInstanceRecord(): the instance map of class '%s' was already destroyed", _name);
		return nullptr;
	}

	InstanceMap::iterator it = _instanceMap->find(instance);
	if (it == _instanceMap->end())
		return nullptr;

	return &it->second;
}

void *ClassInfo::findInstanceBySerial(int32 serial) {
	if (!_instanceMap) {
		warning("ClassInfo::findInstanceBySerial(): the instance map of class '%s' was already destroyed", _name);
		return nullptr;
	}

	for (InstanceMap::iterator it = _instanceMap->begin(); it != _instanceMap->end(); ++it) {
		if (it->second.instanceSerial == serial)
			return it->first;
	}

	return nullptr;
}

void ClassInfo::setContainedRecords(const ContainedRecord *records, int32 count) {
	_containedRecords = records;
	_containedRecordCount = count;
}

void ClassInfo::unregisterRange(void *start, size_t size) {
	uintptr first = (uintptr)start;
	uintptr limit = first + size;

	for (ClassInfo *info = g_engine->_firstClassInfo; info; info = info->_next) {
		if (!info->_instanceMap)
			continue;

		InstanceMap::iterator it = info->_instanceMap->lower_bound((void *)first);

		while (it != info->_instanceMap->end() && (uintptr)it->first < limit)
			it = info->_instanceMap->erase(it);
	}
}

void ClassInfo::registerNativeSizes() {
	struct NativeSize {
		const char *className;
		int32 size;
	};

	static const NativeSize sizes[] = {
		{"ActionData", sizeof(ActionData)},
		{"TopicPopupCallback", sizeof(TopicPopupCallback)},
		{"ActionMgr", sizeof(ActionMgr)},
		{"Actor", sizeof(Actor)},
		{"ActorFace", sizeof(ActorFace)},
		{"ActorFidget", sizeof(ActorFidget)},
		{"ActorLookit", sizeof(ActorLookit)},
		{"ActorSchedule", sizeof(ActorSchedule)},
		{"ActorWalker", sizeof(ActorWalker)},
		{"AngelScene", sizeof(AngelScene)},
		{"AnimatedControl", sizeof(AnimatedControl)},
		{"AnimRecord", sizeof(AnimRecord)},
		{"Animator", sizeof(Animator)},
		{"AnimGasProp", sizeof(AnimGasProp)},
		{"AnimProp", sizeof(AnimProp)},
		{"AnimSequence", sizeof(AnimSequence)},
		{"StripSequence", sizeof(StripSequence)},
		{"SeriesSequence", sizeof(SeriesSequence)},
		{"AnimSequencer", sizeof(AnimSequencer)},
		{"App", sizeof(App)},
		{"SRepRttiBase", sizeof(SRepRttiBase)},
		{"ScrNode", sizeof(ScrNode)},
		{"AnimNode", sizeof(AnimNode)},
		{"ChooseWalkNode", sizeof(ChooseWalkNode)},
		{"ClearMoodNode", sizeof(ClearMoodNode)},
		{"DlgNode", sizeof(DlgNode)},
		{"ExpressionNode", sizeof(ExpressionNode)},
		{"GlanceNode", sizeof(GlanceNode)},
		{"GotoNode", sizeof(GotoNode)},
		{"HdrNode", sizeof(HdrNode)},
		{"IfNode", sizeof(IfNode)},
		{"LabelNode", sizeof(LabelNode)},
		{"ListNode", sizeof(ListNode)},
		{"LocationNode", sizeof(LocationNode)},
		{"LookAtNode", sizeof(LookAtNode)},
		{"LoopNode", sizeof(LoopNode)},
		{"MathNode", sizeof(MathNode)},
		{"NewIdleNode", sizeof(NewIdleNode)},
		{"OneOfNode", sizeof(OneOfNode)},
		{"ResetIPOSNode", sizeof(ResetIPOSNode)},
		{"SetMoodNode", sizeof(SetMoodNode)},
		{"StopLookAtNode", sizeof(StopLookAtNode)},
		{"TurnHeadNode", sizeof(TurnHeadNode)},
		{"WaitNode", sizeof(WaitNode)},
		{"WalkToNode", sizeof(WalkToNode)},
		{"CleanupScript", sizeof(CleanupScript)},
		{"AutoScript", sizeof(AutoScript)},
		{"BackgroundControl", sizeof(BackgroundControl)},
		{"BarnFileMgr", sizeof(BarnFileMgr)},
		{"BinocsController", sizeof(BinocsController)},
		{"BinocsLayer", sizeof(BinocsLayer)},
		{"BridgeViewport", sizeof(BridgeViewport)},
		{"BridgeScene", sizeof(BridgeScene)},
		{"Button", sizeof(Button)},
		{"ToggleButton", sizeof(ToggleButton)},
		{"HoldButton", sizeof(HoldButton)},
		{"Callback", sizeof(Callback)},
		{"CallbackMgr", sizeof(CallbackMgr)},
		{"CameraController", sizeof(CameraController)},
		{"CameraControllerPopper", sizeof(CameraControllerPopper)},
		{"GlideController", sizeof(GlideController)},
		{"InspectGlideController", sizeof(InspectGlideController)},
		{"UserCameraController", sizeof(UserCameraController)},
		{"UserSceneController", sizeof(UserSceneController)},
		{"Camera", sizeof(Camera)},
		{"CameraAngleSpec", sizeof(CameraAngleSpec)},
		{"CameraAngle", sizeof(CameraAngle)},
		{"CameraAngleMgr", sizeof(CameraAngleMgr)},
		{"Caption", sizeof(Caption)},
		{"CaptionMgr", sizeof(CaptionMgr)},
		{"ChessScene", sizeof(ChessScene)},
		{"CircleScene", sizeof(CircleScene)},
		{"CloseUpLayer", sizeof(CloseUpLayer)},
		{"Collision", sizeof(Collision)},
		{"StaticConfig", sizeof(StaticConfig)},
		{"ConfigParser", sizeof(ConfigParser)},
		{"ConfigFile", sizeof(ConfigFile)},
		{"ConsoleBuffer", sizeof(ConsoleBuffer)},
		{"ConsoleDisplay", sizeof(ConsoleDisplay)},
		{"ConsoleCommand", sizeof(ConsoleCommand)},
		{"Console", sizeof(Console)},
		{"MiniConsoleDisplay", sizeof(MiniConsoleDisplay)},
		{"MiniConsoleCommand", sizeof(MiniConsoleCommand)},
		{"MiniConsole", sizeof(MiniConsole)},
		{"Constrainer", sizeof(Constrainer)},
		{"BasicConstrainer", sizeof(BasicConstrainer)},
		{"Control", sizeof(Control)},
		{"ColorControl", sizeof(ColorControl)},
		{"SpriteControl", sizeof(SpriteControl)},
		{"TextControl", sizeof(TextControl)},
		{"FadingTextControl", sizeof(FadingTextControl)},
		{"MoveResizeUtil", sizeof(MoveResizeUtil)},
		{"LockedDragUtil", sizeof(LockedDragUtil)},
		{"AppearanceUtil", sizeof(AppearanceUtil)},
		{"MouseTrap", sizeof(MouseTrap)},
		{"AlphaFader", sizeof(AlphaFader)},
		{"ConversationData", sizeof(ConversationData)},
		{"Conversation", sizeof(Conversation)},
		{"ConversationMgr", sizeof(ConversationMgr)},
		{"CoordinateDeviceScene", sizeof(CoordinateDeviceScene)},
		{"CScript", sizeof(CScript)},
		{"Cursor", sizeof(Cursor)},
		{"FakeControl", sizeof(FakeControl)},
		{"LocalTimer", sizeof(LocalTimer)},
		{"CursorMgr", sizeof(CursorMgr)},
		{"CursorSpec", sizeof(CursorSpec)},
		{"HideCursor", sizeof(HideCursor)},
		{"ForceShowCursor", sizeof(ForceShowCursor)},
		{"CyclerControl", sizeof(CyclerControl)},
		{"DebugMgr", sizeof(DebugMgr)},
		{"DevControl", sizeof(DevControl)},
		{"KillIndicator", sizeof(KillIndicator)},
		{"DevIndicator", sizeof(DevIndicator)},
		{"ViewportIndicator", sizeof(ViewportIndicator)},
		{"TextIndicator", sizeof(TextIndicator)},
		{"DialogueLine", sizeof(DialogueLine)},
		{"DialogueSeq", sizeof(DialogueSeq)},
		{"DialogueMgr", sizeof(DialogueMgr)},
		{"PathLink", sizeof(PathLink)},
		{"PathSegment", sizeof(PathSegment)},
		{"PathNode", sizeof(PathNode)},
		{"PathFollower", sizeof(PathFollower)},
		{"APathFinder", sizeof(APathFinder)},
		{"FinderStack", sizeof(FinderStack)},
		{"FinderNode", sizeof(FinderNode)},
		{"DrivingLayer", sizeof(DrivingLayer)},
		{"DrivingHotspot", sizeof(DrivingHotspot)},
		{"SingleLineEditBox", sizeof(SingleLineEditBox)},
		{"MultiLineEditBox", sizeof(MultiLineEditBox)},
		{"BroadcastTarget", sizeof(BroadcastTarget)},
		{"EventHandler", sizeof(EventHandler)},
		{"FileMgr", sizeof(FileMgr)},
		{"FingerprintLayer", sizeof(FingerprintLayer)},
		{"FlagMgr", sizeof(FlagMgr)},
		{"GameEngine", sizeof(Gk3Engine)},
		{"GameLayer", sizeof(GameLayer)},
		{"ActionSkipper", sizeof(ActionSkipper)},
		{"HandsOffControl", sizeof(HandsOffControl)},
		{"GameState", sizeof(GameState)},
		{"AnimBase", sizeof(AnimBase)},
		{"GenericWaiterAction", sizeof(GenericWaiterAction)},
		{"GenericWaiter", sizeof(GenericWaiter)},
		{"GenericWarper", sizeof(GenericWarper)},
		{"GenericActionWaiter", sizeof(GenericActionWaiter)},
		{"LayerOpener", sizeof(LayerOpener)},
		{"LayerCloser", sizeof(LayerCloser)},
		{"GenericFSM", sizeof(GenericFSM)},
		{"GenericAction", sizeof(GenericAction)},
		{"GenericActionFSM", sizeof(GenericActionFSM)},
		{"GenericTimer", sizeof(GenericTimer)},
		{"Generics", sizeof(Generics)},
		{"GizmoBase", sizeof(GizmoBase)},
		{"KillGizmo", sizeof(KillGizmo)},
		{"Gizmo", sizeof(Gizmo)},
		{"PositionGizmo", sizeof(PositionGizmo)},
		{"CameraAngleGizmo", sizeof(CameraAngleGizmo)},
		{"WalkerBoundaryGizmo", sizeof(WalkerBoundaryGizmo)},
		{"GlobalLightGizmo", sizeof(GlobalLightGizmo)},
		{"HeadTurn", sizeof(HeadTurn)},
		{"HolyScene", sizeof(HolyScene)},
		{"HookControl", sizeof(HookControl)},
		{"StackedHookControl", sizeof(StackedHookControl)},
		{"Inset", sizeof(Inset)},
		{"InsetData", sizeof(InsetData)},
		{"PrivateBottomLayer", sizeof(PrivateBottomLayer)},
		{"PauseCookie", sizeof(PauseCookie)},
		{"UITranslator", sizeof(UITranslator)},
		{"InterfaceMgr", sizeof(InterfaceMgr)},
		{"InventoryLayer", sizeof(InventoryLayer)},
		{"LangolierScene", sizeof(LangolierScene)},
		{"LaserScene", sizeof(LaserScene)},
		{"Layer", sizeof(Layer)},
		{"LayerMgr", sizeof(LayerMgr)},
		{"ListBox", sizeof(ListBox)},
		{"ListItemData", sizeof(ListItemData)},
		{"ListItem", sizeof(ListItem)},
		{"TextBox", sizeof(TextBox)},
		{"TitleBar", sizeof(TitleBar)},
		{"LoadSaveLayer", sizeof(LoadSaveLayer)},
		{"LoadGameLayer", sizeof(LoadGameLayer)},
		{"SaveGameLayer", sizeof(SaveGameLayer)},
		{"SaveGameEditControl", sizeof(SaveGameEditControl)},
		{"LSRLayer", sizeof(LSRLayer)},
		{"Menu", sizeof(Menu)},
		{"PauseLayer", sizeof(PauseLayer)},
		{"ConfirmQuitLayer", sizeof(ConfirmQuitLayer)},
		{"ModalMessageLayer", sizeof(ModalMessageLayer)},
		{"TimeBlockLayer", sizeof(TimeBlockLayer)},
		{"DeathLayer", sizeof(DeathLayer)},
		{"FinishedLayer", sizeof(FinishedLayer)},
		{"ModelObject", sizeof(ModelObject)},
		{"MovieControl", sizeof(MovieControl)},
		{"MovieLayer", sizeof(MovieLayer)},
		{"NounList", sizeof(NounList)},
		{"NounObject", sizeof(NounObject)},
		{"NVCIndex", sizeof(NVCIndex)},
		{"NounNode", sizeof(NounNode)},
		{"VerbNode", sizeof(VerbNode)},
		{"CaseNode", sizeof(CaseNode)},
		{"Multilink", sizeof(Multilink)},
		{"Observer", sizeof(Observer)},
		{"Subject", sizeof(Subject)},
		{"ParentControl", sizeof(ParentControl)},
		{"PathFileMgr", sizeof(PathFileMgr)},
		{"PathWalker", sizeof(PathWalker)},
		{"Plate", sizeof(Plate)},
		{"Position", sizeof(Position)},
		{"PrimitiveOwner", sizeof(PrimitiveOwner)},
		{"PrimitiveMgr", sizeof(PrimitiveMgr)},
		{"Thumbnail", sizeof(Thumbnail)},
		{"CameraBar", sizeof(CameraBar)},
		{"SelectionDisplayBox", sizeof(SelectionDisplayBox)},
		{"SoundOptionsBar", sizeof(SoundOptionsBar)},
		{"AdvancedGraphicsOptionsBar", sizeof(AdvancedGraphicsOptionsBar)},
		{"GraphicsOptionsBar", sizeof(GraphicsOptionsBar)},
		{"GameOptionsBar", sizeof(GameOptionsBar)},
		{"AdvancedOptionsBar", sizeof(AdvancedOptionsBar)},
		{"OptionsBar", sizeof(OptionsBar)},
		{"RCBarData", sizeof(RCBarData)},
		{"RCBar", sizeof(RCBar)},
		{"GameHelpText", sizeof(GameHelpText)},
		{"GameHelpLayer", sizeof(GameHelpLayer)},
		{"ConfigControlsLayer", sizeof(ConfigControlsLayer)},
		{"RCBarPopper", sizeof(RCBarPopper)},
		{"RegionColl", sizeof(RegionColl)},
		{"Registry", sizeof(Registry)},
		{"ReportStream", sizeof(ReportStream)},
		{"ReportIndicator", sizeof(ReportIndicator)},
		{"ReportGraph", sizeof(ReportGraph)},
		{"FrameDelayGraph", sizeof(FrameDelayGraph)},
		{"PageFaultGraph", sizeof(PageFaultGraph)},
		{"ReportMgr", sizeof(ReportMgr)},
		{"Scene", sizeof(Scene)},
		{"SceneData", sizeof(SceneData)},
		{"ScoreMgr", sizeof(ScoreMgr)},
		{"ScrollTarget", sizeof(ScrollTarget)},
		{"ScrollThumb", sizeof(ScrollThumb)},
		{"ScrollBar", sizeof(ScrollBar)},
		{"SheepEngine", sizeof(SheepEngine)},
		{"AutoInputDialog", sizeof(AutoInputDialog)},
		{"ZoomWindow", sizeof(ZoomWindow)},
		{"LanguageChooser", sizeof(LanguageChooser)},
		{"AnalyseWindow", sizeof(AnalyseWindow)},
		{"AnagramWindow", sizeof(AnagramWindow)},
		{"SidneyContentNodeImage", sizeof(SidneyContentNodeImage)},
		{"SidneyContentNodeList", sizeof(SidneyContentNodeList)},
		{"SidneyContentNodeText", sizeof(SidneyContentNodeText)},
		{"SidneyContentNode", sizeof(SidneyContentNode)},
		{"SidneyContentNodeP", sizeof(SidneyContentNodeP)},
		{"SidneyEMailFile", sizeof(SidneyEMailFile)},
		{"SidneyContentWindow", sizeof(SidneyContentWindow)},
		{"SidneyEMailScreen", sizeof(SidneyEMailScreen)},
		{"EMailForm", sizeof(EMailForm)},
		{"EMailInfo", sizeof(EMailInfo)},
		{"EMailText", sizeof(EMailText)},
		{"EMailButtons", sizeof(EMailButtons)},
		{"SolomonLayout", sizeof(SolomonLayout)},
		{"HermeticalSymbols", sizeof(HermeticalSymbols)},
		{"SidneyMainScreen", sizeof(SidneyMainScreen)},
		{"SidneyMakeIDScreen", sizeof(SidneyMakeIDScreen)},
		{"IDMaker", sizeof(IDMaker)},
		{"SidneyMapScreen", sizeof(SidneyMapScreen)},
		{"SidneyMainMap", sizeof(SidneyMainMap)},
		{"SidneyScrollMap", sizeof(SidneyScrollMap)},
		{"SidneyPrimitive", sizeof(SidneyPrimitive)},
		{"SidneyLine", sizeof(SidneyLine)},
		{"SidneyPoint", sizeof(SidneyPoint)},
		{"SidneyCircle", sizeof(SidneyCircle)},
		{"SidneyGrid", sizeof(SidneyGrid)},
		{"SidneySquare", sizeof(SidneySquare)},
		{"SidneyHexagram", sizeof(SidneyHexagram)},
		{"SidneySerpent", sizeof(SidneySerpent)},
		{"SidneyTheSite", sizeof(SidneyTheSite)},
		{"SidneyButton", sizeof(SidneyButton)},
		{"SidneyStickyButton", sizeof(SidneyStickyButton)},
		{"SidneyMenu", sizeof(SidneyMenu)},
		{"SidneyMenuName", sizeof(SidneyMenuName)},
		{"SidneyMessageBox", sizeof(SidneyMessageBox)},
		{"SidneyListBoxData", sizeof(SidneyListBoxData)},
		{"SidneyListBox", sizeof(SidneyListBox)},
		{"SidneyTitleBar", sizeof(SidneyTitleBar)},
		{"SidneyControl", sizeof(SidneyControl)},
		{"SidneyTextControl", sizeof(SidneyTextControl)},
		{"SidneyStatusMessage", sizeof(SidneyStatusMessage)},
		{"SidneyWindow", sizeof(SidneyWindow)},
		{"SidneyMgr", sizeof(SidneyMgr)},
		{"SidneyFile", sizeof(SidneyFile)},
		{"SidneyFingerprintFile", sizeof(SidneyFingerprintFile)},
		{"SidneySearchScreen", sizeof(SidneySearchScreen)},
		{"SidneySearchEditControl", sizeof(SidneySearchEditControl)},
		{"SearchWindow", sizeof(SearchWindow)},
		{"SidneySuspectsScreen", sizeof(SidneySuspectsScreen)},
		{"LinkWindow", sizeof(LinkWindow)},
		{"MatchWindow", sizeof(MatchWindow)},
		{"SidneyTranslateScreen", sizeof(SidneyTranslateScreen)},
		{"TranslateWindow", sizeof(TranslateWindow)},
		{"ArcadiaYesNoBox", sizeof(ArcadiaYesNoBox)},
		{"ArcadiaInputBox", sizeof(ArcadiaInputBox)},
		{"ArcadiaEditControl", sizeof(ArcadiaEditControl)},
		{"SifData", sizeof(SifData)},
		{"SndTrack", sizeof(SndTrack)},
		{"SoundTrackPauseCookie", sizeof(SoundTrackPauseCookie)},
		{"SoundTrackMgr", sizeof(SoundTrackMgr)},
		{"Stage", sizeof(Stage)},
		{"StageCallback", sizeof(StageCallback)},
		{"StageTimer", sizeof(StageTimer)},
		{"StageMgr", sizeof(StageMgr)},
		{"SceneLoad", sizeof(SceneLoad)},
		{"Timer", sizeof(Timer)},
		{"TitleLayer", sizeof(TitleLayer)},
		{"ToolTipSpec", sizeof(ToolTipSpec)},
		{"ToolTip", sizeof(ToolTip)},
		{"Trigger", sizeof(Trigger)},
		{"TriggerColl", sizeof(TriggerColl)},
		{"VerbChooser", sizeof(VerbChooser)},
		{"Viewport", sizeof(Viewport)},
		{"SpriteViewport", sizeof(SpriteViewport)},
		{"GAutoSprite", sizeof(GAutoSprite)},
		{"GEngine", sizeof(Gk3Engine)},
		{"GNotifyTarget", sizeof(GNotifyTarget)},
		{"GNotifyTargetList", sizeof(GNotifyTargetList)},
		{"GFileMgr", sizeof(GFileMgr)},
		{"GSimpleFileMgr", sizeof(GSimpleFileMgr)},
		{"GCacheCookie", sizeof(GCacheCookie)},
		{"GPauseCookie", sizeof(GPauseCookie)},
		{"GMousePainter", sizeof(GMousePainter)},
		{"GConfigFile", sizeof(GConfigFile)},
		{"GCamera", sizeof(GCamera)},
		{"XSheepEngine", sizeof(XSheepEngine)},
		{"XSheepMachine", sizeof(XSheepMachine)},
		{"ZReporter", sizeof(ZReporter)},
		{"ZBasicReporter", sizeof(ZBasicReporter)},
		{"GSoundMgr", sizeof(GSoundMgr)}
	};

	for (int32 i = 0; i < (int32)ARRAYSIZE(sizes); i++) {
		ClassInfo *info = findByName(sizes[i].className);

		if (!info) {
			if (Gk3Engine::isDeveloperMode())
				warning("ClassInfo::registerNativeSizes(): class '%s' is not registered", sizes[i].className);

			continue;
		}

		info->setNativeSize(sizes[i].size);
	}
}

void Gk3Engine::serializeGameEngineFieldsCallback(void *object, Persist *persist, int version) {
	static_cast<Gk3Engine *>(object)->serializeGameEngineFields(persist, version);
}

void Gk3Engine::serializeGEngineFieldsCallback(void *object, Persist *persist, int version) {
	static_cast<Gk3Engine *>(object)->serializeGEngineFields(persist, version);
}

ClassInfo *Gk3Engine::initGameEngineClassInfo() {
	static const char *const parents[] = {"GEngine"};

	return new ClassInfo("GameEngine", 4, 1392, 85, nullptr, &Gk3Engine::serializeGameEngineFieldsCallback, nullptr, 1, parents);
}

ClassInfo *Gk3Engine::initGEngineClassInfo() {
	static const char *const parents[] = {"GNotifyTarget"};

	return new ClassInfo("GEngine", 33, 1084, 50, nullptr, &Gk3Engine::serializeGEngineFieldsCallback, nullptr, 1, parents);
}

void Gk3Engine::registerClasses() {
	bool developer = isDeveloperMode();

	ActionData::initClassInfo();
	TopicPopupCallback::initClassInfo();
	ActionMgr::initClassInfo();
	Actor::initClassInfo();
	ActorFace::initClassInfo();
	ActorFidget::initClassInfo();
	ActorLookit::initClassInfo();
	ActorSchedule::initClassInfo();
	ActorWalker::initClassInfo();
	AngelScene::initClassInfo();
	AnimatedControl::initClassInfo();
	AnimRecord::initClassInfo();
	Animator::initClassInfo();
	AnimGasProp::initClassInfo();
	AnimProp::initClassInfo();
	AnimSequence::initClassInfo();
	StripSequence::initClassInfo();
	SeriesSequence::initClassInfo();
	AnimSequencer::initClassInfo();
	App::initClassInfo();
	SRepRttiBase::initClassInfo();
	ScrNode::initClassInfo();
	AnimNode::initClassInfo();
	ChooseWalkNode::initClassInfo();
	ClearMoodNode::initClassInfo();
	DlgNode::initClassInfo();
	ExpressionNode::initClassInfo();
	GlanceNode::initClassInfo();
	GotoNode::initClassInfo();
	HdrNode::initClassInfo();
	IfNode::initClassInfo();
	LabelNode::initClassInfo();
	ListNode::initClassInfo();
	LocationNode::initClassInfo();
	LookAtNode::initClassInfo();
	LoopNode::initClassInfo();
	MathNode::initClassInfo();
	NewIdleNode::initClassInfo();
	OneOfNode::initClassInfo();
	ResetIPOSNode::initClassInfo();
	SetMoodNode::initClassInfo();
	StopLookAtNode::initClassInfo();
	TurnHeadNode::initClassInfo();
	WaitNode::initClassInfo();
	WalkToNode::initClassInfo();
	CleanupScript::initClassInfo();
	AutoScript::initClassInfo();
	BackgroundControl::initClassInfo();
	BarnFileMgr::initClassInfo();
	BinocsController::initClassInfo();
	BinocsLayer::initClassInfo();
	BridgeViewport::initClassInfo();
	BridgeScene::initClassInfo();
	Button::initClassInfo();
	ToggleButton::initClassInfo();
	HoldButton::initClassInfo();
	Callback::initClassInfo();
	CallbackMgr::initClassInfo();
	CameraController::initClassInfo();
	CameraControllerPopper::initClassInfo();
	GlideController::initClassInfo();
	InspectGlideController::initClassInfo();
	UserCameraController::initClassInfo();
	UserSceneController::initClassInfo();
	Camera::initClassInfo();
	CameraAngleSpec::initClassInfo();
	CameraAngle::initClassInfo();
	CameraAngleMgr::initClassInfo();
	Caption::initClassInfo();
	CaptionMgr::initClassInfo();
	ChessScene::initClassInfo();
	CircleScene::initClassInfo();
	CloseUpLayer::initClassInfo();
	Collision::initClassInfo();
	StaticConfig::initClassInfo();
	ConfigParser::initClassInfo();
	ConfigFile::initClassInfo();

	if (developer) {
		ConsoleBuffer::initClassInfo();
		ConsoleDisplay::initClassInfo();
		ConsoleCommand::initClassInfo();
		Console::initClassInfo();
	}

	MiniConsoleDisplay::initClassInfo();
	MiniConsoleCommand::initClassInfo();
	MiniConsole::initClassInfo();
	Constrainer::initClassInfo();
	BasicConstrainer::initClassInfo();
	Control::initClassInfo();
	ColorControl::initClassInfo();
	SpriteControl::initClassInfo();
	TextControl::initClassInfo();
	FadingTextControl::initClassInfo();
	MoveResizeUtil::initClassInfo();
	LockedDragUtil::initClassInfo();
	AppearanceUtil::initClassInfo();
	MouseTrap::initClassInfo();
	AlphaFader::initClassInfo();
	ConversationData::initClassInfo();
	Conversation::initClassInfo();
	ConversationMgr::initClassInfo();
	CoordinateDeviceScene::initClassInfo();
	CScript::initClassInfo();
	Cursor::initClassInfo();
	FakeControl::initClassInfo();
	LocalTimer::initClassInfo();
	CursorMgr::initClassInfo();
	CursorSpec::initClassInfo();
	HideCursor::initClassInfo();
	ForceShowCursor::initClassInfo();
	CyclerControl::initClassInfo();

	if (developer) {
		DebugMgr::initClassInfo();
		DevControl::initClassInfo();
		KillIndicator::initClassInfo();
		DevIndicator::initClassInfo();
		ViewportIndicator::initClassInfo();
		TextIndicator::initClassInfo();
	}

	DialogueLine::initClassInfo();
	DialogueSeq::initClassInfo();
	DialogueMgr::initClassInfo();
	PathLink::initClassInfo();
	PathSegment::initClassInfo();
	PathNode::initClassInfo();
	PathFollower::initClassInfo();
	APathFinder::initClassInfo();
	FinderStack::initClassInfo();
	FinderNode::initClassInfo();
	DrivingLayer::initClassInfo();
	DrivingHotspot::initClassInfo();
	SingleLineEditBox::initClassInfo();
	MultiLineEditBox::initClassInfo();
	BroadcastTarget::initClassInfo();
	EventHandler::initClassInfo();
	FileMgr::initClassInfo();
	FingerprintLayer::initClassInfo();
	FlagMgr::initClassInfo();
	initGameEngineClassInfo();
	GameLayer::initClassInfo();
	ActionSkipper::initClassInfo();
	HandsOffControl::initClassInfo();
	GameState::initClassInfo();
	AnimBase::initClassInfo();
	GenericWaiterAction::initClassInfo();
	GenericWaiter::initClassInfo();
	GenericWarper::initClassInfo();
	GenericActionWaiter::initClassInfo();
	LayerOpener::initClassInfo();
	LayerCloser::initClassInfo();
	GenericFSM::initClassInfo();
	GenericAction::initClassInfo();
	GenericActionFSM::initClassInfo();
	GenericTimer::initClassInfo();
	Generics::initClassInfo();

	if (developer) {
		GizmoBase::initClassInfo();
		KillGizmo::initClassInfo();
		Gizmo::initClassInfo();
		PositionGizmo::initClassInfo();
		CameraAngleGizmo::initClassInfo();
		WalkerBoundaryGizmo::initClassInfo();
		GlobalLightGizmo::initClassInfo();
	}

	HeadTurn::initClassInfo();
	HolyScene::initClassInfo();
	HookControl::initClassInfo();
	StackedHookControl::initClassInfo();
	Inset::initClassInfo();
	InsetData::initClassInfo();
	PrivateBottomLayer::initClassInfo();
	PauseCookie::initClassInfo();
	UITranslator::initClassInfo();
	InterfaceMgr::initClassInfo();
	InventoryLayer::initClassInfo();
	LangolierScene::initClassInfo();
	LaserScene::initClassInfo();
	Layer::initClassInfo();
	LayerMgr::initClassInfo();
	ListBox::initClassInfo();
	ListItemData::initClassInfo();
	ListItem::initClassInfo();
	TextBox::initClassInfo();
	TitleBar::initClassInfo();
	LoadSaveLayer::initClassInfo();
	LoadGameLayer::initClassInfo();
	SaveGameLayer::initClassInfo();
	SaveGameEditControl::initClassInfo();
	LSRLayer::initClassInfo();
	Menu::initClassInfo();
	PauseLayer::initClassInfo();
	ConfirmQuitLayer::initClassInfo();
	ModalMessageLayer::initClassInfo();
	TimeBlockLayer::initClassInfo();
	DeathLayer::initClassInfo();
	FinishedLayer::initClassInfo();
	ModelObject::initClassInfo();
	MovieControl::initClassInfo();
	MovieLayer::initClassInfo();
	NounList::initClassInfo();
	NounObject::initClassInfo();
	NVCIndex::initClassInfo();
	NounNode::initClassInfo();
	VerbNode::initClassInfo();
	CaseNode::initClassInfo();
	Multilink::initClassInfo();
	Observer::initClassInfo();

	if (!developer)
		Observer::initDevObserverClassInfo();

	Subject::initClassInfo();

	if (!developer)
		Subject::initDevSubjectClassInfo();

	ParentControl::initClassInfo();
	PathFileMgr::initClassInfo();
	PathWalker::initClassInfo();
	Plate::initClassInfo();
	Position::initClassInfo();

	if (developer) {
		PrimitiveOwner::initClassInfo();
		PrimitiveMgr::initClassInfo();
	}

	Thumbnail::initClassInfo();
	CameraBar::initClassInfo();
	SelectionDisplayBox::initClassInfo();
	SoundOptionsBar::initClassInfo();
	AdvancedGraphicsOptionsBar::initClassInfo();
	GraphicsOptionsBar::initClassInfo();
	GameOptionsBar::initClassInfo();
	AdvancedOptionsBar::initClassInfo();
	OptionsBar::initClassInfo();
	RCBarData::initClassInfo();
	RCBar::initClassInfo();
	GameHelpText::initClassInfo();
	GameHelpLayer::initClassInfo();
	ConfigControlsLayer::initClassInfo();
	RCBarPopper::initClassInfo();
	RegionColl::initClassInfo();
	Registry::initClassInfo();
	ReportStream::initClassInfo();

	if (developer) {
		ReportIndicator::initClassInfo();
		ReportGraph::initClassInfo();
		FrameDelayGraph::initClassInfo();
		PageFaultGraph::initClassInfo();
	}

	ReportMgr::initClassInfo();
	Scene::initClassInfo();
	SceneData::initClassInfo();
	ScoreMgr::initClassInfo();
	ScrollTarget::initClassInfo();
	ScrollThumb::initClassInfo();
	ScrollBar::initClassInfo();
	SheepEngine::initClassInfo();
	AutoInputDialog::initClassInfo();
	ZoomWindow::initClassInfo();
	LanguageChooser::initClassInfo();
	AnalyseWindow::initClassInfo();
	AnagramWindow::initClassInfo();
	SidneyContentNodeImage::initClassInfo();
	SidneyContentNodeList::initClassInfo();
	SidneyContentNodeText::initClassInfo();
	SidneyContentNode::initClassInfo();
	SidneyContentNodeP::initClassInfo();
	SidneyEMailFile::initClassInfo();
	SidneyContentWindow::initClassInfo();
	SidneyEMailScreen::initClassInfo();
	EMailForm::initClassInfo();
	EMailInfo::initClassInfo();
	EMailText::initClassInfo();
	EMailButtons::initClassInfo();
	SolomonLayout::initClassInfo();
	HermeticalSymbols::initClassInfo();
	SidneyMainScreen::initClassInfo();
	SidneyMakeIDScreen::initClassInfo();
	IDMaker::initClassInfo();
	SidneyMapScreen::initClassInfo();
	SidneyMainMap::initClassInfo();
	SidneyScrollMap::initClassInfo();
	SidneyPrimitive::initClassInfo();
	SidneyLine::initClassInfo();
	SidneyPoint::initClassInfo();
	SidneyCircle::initClassInfo();
	SidneyGrid::initClassInfo();
	SidneySquare::initClassInfo();
	SidneyHexagram::initClassInfo();
	SidneySerpent::initClassInfo();
	SidneyTheSite::initClassInfo();
	SidneyButton::initClassInfo();
	SidneyStickyButton::initClassInfo();
	SidneyMenu::initClassInfo();
	SidneyMenuName::initClassInfo();
	SidneyMessageBox::initClassInfo();
	SidneyListBoxData::initClassInfo();
	SidneyListBox::initClassInfo();
	SidneyTitleBar::initClassInfo();
	SidneyControl::initClassInfo();
	SidneyTextControl::initClassInfo();
	SidneyStatusMessage::initClassInfo();
	SidneyWindow::initClassInfo();
	SidneyMgr::initClassInfo();
	SidneyFile::initClassInfo();
	SidneyFingerprintFile::initClassInfo();
	SidneySearchScreen::initClassInfo();
	SidneySearchEditControl::initClassInfo();
	SearchWindow::initClassInfo();
	SidneySuspectsScreen::initClassInfo();
	LinkWindow::initClassInfo();
	MatchWindow::initClassInfo();
	SidneyTranslateScreen::initClassInfo();
	TranslateWindow::initClassInfo();
	ArcadiaYesNoBox::initClassInfo();
	ArcadiaInputBox::initClassInfo();
	ArcadiaEditControl::initClassInfo();
	SifData::initClassInfo();
	SndTrack::initClassInfo();
	SoundTrackPauseCookie::initClassInfo();
	SoundTrackMgr::initClassInfo();
	Stage::initClassInfo();
	StageCallback::initClassInfo();
	StageTimer::initClassInfo();
	StageMgr::initClassInfo();
	SceneLoad::initClassInfo();
	Timer::initClassInfo();
	TitleLayer::initClassInfo();
	ToolTipSpec::initClassInfo();
	ToolTip::initClassInfo();
	Trigger::initClassInfo();
	TriggerColl::initClassInfo();
	VerbChooser::initClassInfo();
	Viewport::initClassInfo();
	SpriteViewport::initClassInfo();
	GAutoSprite::initClassInfo();

	if (developer)
		initGEngineClassInfo();

	GNotifyTarget::initClassInfo();
	GNotifyTargetList::initClassInfo();

	if (!developer)
		initGEngineClassInfo();

	GFileMgr::initClassInfo();
	GSimpleFileMgr::initClassInfo();
	GCacheCookie::initClassInfo();
	GPauseCookie::initClassInfo();
	GMousePainter::initClassInfo();
	GConfigFile::initClassInfo();
	GCamera::initClassInfo();
	XSheepEngine::initClassInfo();
	XSheepMachine::initClassInfo();
	ZReporter::initClassInfo();
	ZBasicReporter::initClassInfo();
	GSoundMgr::initClassInfo();

	ClassInfo::registerNativeSizes();

	if (!isDeveloperMode())
		ClassInfo::registerProductionSizes();

	ClassInfo::registerContainedRecords(isDeveloperMode());

	if (isChineseBuild())
		ClassInfo::registerChineseEdition();
}

} // End of namespace Gk3
