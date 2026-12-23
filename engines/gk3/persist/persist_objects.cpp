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

#include "gk3/base/generic_timer_array.h"
#include "gk3/base/notify.h"
#include "gk3/base/ptr_array.h"
#include "gk3/base/safe_ptr_list.h"
#include "gk3/game/avoid_entry.h"
#include "gk3/game/laser_data.h"
#include "gk3/gk3.h"
#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/interface/cursor_mgr.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"
#include "gk3/sheep/background_sheep.h"
#include "gk3/sidney/search_dialog_entry.h"
#include "gk3/sidney/search_score_entry.h"

namespace Gk3 {

bool Persist::persistPlatePtrArray(const char *name, Plate **first, Plate **last, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistPlatePtrElements(first, last);
	return result;
}

bool Persist::persistPlatePtrElements(Plate **first, Plate **last) {
	bool result = true;
	int32 index = 0;

	for (Plate **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("Plate")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistPointerArray(const char *name, FinderNode **first, FinderNode **last, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistPointerArrayElements(first, last);
	return result;
}

bool Persist::persistPointerArrayElements(FinderNode **first, FinderNode **last) {
	bool result = true;
	int32 index = 0;

	for (FinderNode **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("FinderNode")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistPointerArray(const char *name, DrivingHotspot **first, DrivingHotspot **last, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistPointerArrayElements(first, last);
	return result;
}

bool Persist::persistPointerArrayElements(DrivingHotspot **first, DrivingHotspot **last) {
	bool result = true;
	int32 index = 0;

	for (DrivingHotspot **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("DrivingHotspot")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistPointerArray(const char *name, ColorControl **first, ColorControl **last, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistPointerElements(first, last);
	return result;
}

bool Persist::persistPointerElements(ColorControl **first, ColorControl **last) {
	bool result = true;
	int32 index = 0;

	for (ColorControl **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("ColorControl")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistVectorElements(Primitive **first, Primitive **last) {
	bool result = true;
	int32 index = 0;

	for (Primitive **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("Subject")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistVectorElements(Subject **first, Subject **last) {
	bool result = true;
	int32 index = 0;

	for (Subject **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("Subject")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistVectorElements(ReportStream **first, ReportStream **last) {
	bool result = true;
	int32 index = 0;

	for (ReportStream **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("ReportStream")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistVectorElements(ReportGraph **first, ReportGraph **last) {
	bool result = true;
	int32 index = 0;

	for (ReportGraph **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("ReportGraph")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistVectorElements(GConfigFile **first, GConfigFile **last) {
	bool result = true;
	int32 index = 0;

	for (GConfigFile **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("GConfigFile")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistVectorElements(StageTimer **first, StageTimer **last) {
	bool result = true;
	int32 index = 0;

	for (StageTimer **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("StageTimer")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistLayerPtrRange(const char *name, Layer **first, Layer **last, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistLayerPtrRangeElements(first, last);
	return result;
}

bool Persist::persistLayerPtrRangeElements(Layer **first, Layer **last) {
	bool result = true;
	int32 index = 0;

	for (Layer **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("Layer")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistButtonRefRange(Button **first, Button **last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;

	for (Button **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("Button")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistPtrArray(const char *name, Thumbnail **first, Thumbnail **last, int32 kind) {
	PersistScope scope(this, name, kind ? kScopeObject : kScopeMember);
	bool result = persistPtrArrayElements(first, last);
	return result;
}

bool Persist::persistPtrArrayElements(Thumbnail **first, Thumbnail **last) {
	bool result = true;
	int32 index = 0;

	for (Thumbnail **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("Thumbnail")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistParentControlPtrArray(const char *name, void **first, void **last, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistParentControlPtrArrayElements(first, last);
	return result;
}

bool Persist::persistParentControlPtrArrayElements(void **first, void **last) {
	bool result = true;
	int32 index = 0;

	for (void **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), current, ClassInfo::findByName("ParentControl")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistLinkWindowArray(const char *name, LinkWindow **first, LinkWindow **last, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistLinkWindowRange(first, last);
	return result;
}

bool Persist::persistLinkWindowRange(LinkWindow **first, LinkWindow **last) {
	bool result = true;
	int32 index = 0;

	for (LinkWindow **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("LinkWindow")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistSidneyWindowArray(const char *name, SidneyWindow **first, SidneyWindow **last, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistSidneyWindowRange(first, last);
	return result;
}

bool Persist::persistSidneyWindowRange(SidneyWindow **first, SidneyWindow **last) {
	bool result = true;
	int32 index = 0;

	for (SidneyWindow **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("SidneyWindow")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistPointer(const char *name, CameraController **pointer) {
	return persistInstanceReference(name, (void **)pointer, ClassInfo::findByName("CameraController"));
}

bool Persist::persistPointer(const char *name, CameraAngle **pointer) {
	return persistInstanceReference(name, (void **)pointer, ClassInfo::findByName("CameraAngle"));
}

bool Persist::persistPosition(const char *name, Position **position) {
	return persistInstanceReference(name, (void **)position, ClassInfo::findByName("Position"));
}

bool Persist::persistConversationDataPtr(const char *name, ConversationData **pointer) {
	return persistInstanceReference(name, (void **)pointer, ClassInfo::findByName("ConversationData"));
}

bool Persist::persistPtrList(const char *name, PtrArray *array, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistPtrListHeader(array, &scope);

	if (!persistPtrArrayElements(array, ClassInfo::findByName("AnimRecord")))
		result = false;

	return result;
}

bool Persist::persistControlList(const char *name, SafePtrList *list, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistControlListCount(list, &scope);

	if (!persistControlListElements((Control **)list->getItems(), (Control **)list->getItems() + list->getCount()))
		result = false;

	return result;
}

bool Persist::persistEventHandlerList(const char *name, SafePtrList *list, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistEventHandlerListCount(list, &scope);

	if (!persistEventHandlerListElements((EventHandler **)list->getItems(), (EventHandler **)list->getItems() + list->getCount()))
		result = false;

	return result;
}

bool Persist::persistBroadcastTargetList(const char *name, SafePtrList *list, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistBroadcastTargetListCount(list, &scope);

	if (!persistBroadcastTargetListElements((BroadcastTarget **)list->getItems(), (BroadcastTarget **)list->getItems() + list->getCount()))
		result = false;

	return result;
}

bool Persist::persistControlListCount(SafePtrList *list, const PersistScope *scope) {
	int32 count = list->getCount();
	Common::String key = scope->getName() + "-count";
	bool result = persistInt(this, key.c_str(), &count, &count);

	list->setSize(count);
	return result;
}

bool Persist::persistControlListElements(Control **first, Control **last) {
	bool result = true;
	int32 index = 0;

	for (Control **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("Control")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistEventHandlerListCount(SafePtrList *list, const PersistScope *scope) {
	int32 count = list->getCount();
	Common::String key = scope->getName() + "-count";
	bool result = persistInt(this, key.c_str(), &count, &count);

	list->setSize(count);
	return result;
}

bool Persist::persistEventHandlerListElements(EventHandler **first, EventHandler **last) {
	bool result = true;
	int32 index = 0;

	for (EventHandler **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("EventHandler")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistBroadcastTargetListCount(SafePtrList *list, const PersistScope *scope) {
	int32 count = list->getCount();
	Common::String key = scope->getName() + "-count";
	bool result = persistInt(this, key.c_str(), &count, &count);

	list->setSize(count);
	return result;
}

bool Persist::persistBroadcastTargetListElements(BroadcastTarget **first, BroadcastTarget **last) {
	bool result = true;
	int32 index = 0;

	for (BroadcastTarget **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("BroadcastTarget")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistPtrArray(const char *name, CursorSpecArray *array, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistPtrArrayAutoDelete(array, &scope);

	if (!persistPtrArrayElements(array, ClassInfo::findByName("CursorSpec")))
		result = false;

	return result;
}

bool Persist::persistPtrArrayAutoDelete(CursorSpecArray *array, const PersistScope *scope) {
	int32 autoDelete = array->getOwnsItems();
	Common::String key = scope->getName() + "-autoDelete";
	bool result = persistValue(this, key.c_str(), &autoDelete, &autoDelete);

	if (!_isSaving)
		array->setOwnsItems(autoDelete != 0);

	if (!persistPtrArrayCount(array, scope))
		return false;

	return result;
}

bool Persist::persistPtrArrayCount(CursorSpecArray *array, const PersistScope *scope) {
	int32 count = array->_count;
	Common::String key = scope->getName() + "-count";
	bool result = persistInt(this, key.c_str(), &count, &count);

	if (count < 0) {
		warning("Persist::persistPtrArrayCount(): negative count %d", count);
		count = 0;
	}

	array->ensureCapacity(count);
	array->_count = count;
	return result;
}

bool Persist::persistTimerArray(const char *name, GenericTimerArray *array, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistTimerArrayHeader(array, &scope);

	if (!persistPtrArrayElements(array, ClassInfo::findByName("GenericTimer")))
		result = false;

	return result;
}

bool Persist::persistTimerArrayHeader(GenericTimerArray *array, const PersistScope *scope) {
	int32 autoDelete = array->getOwnsItems();
	Common::String key = scope->getName() + "-autoDelete";
	bool result = persistValue(this, key.c_str(), &autoDelete, &autoDelete);

	if (!_isSaving)
		array->setOwnsItems(autoDelete != 0);

	if (!persistPtrArrayCount(array, &scope->getName()))
		return false;

	return result;
}

bool Persist::persistPtrArrayCount(PtrArray *array, const Common::String *baseName) {
	int32 count = array->_count;
	Common::String key = *baseName + "-count";
	bool result = persistInt(this, key.c_str(), &count, &count);

	if (count < 0) {
		warning("Persist::persistPtrArrayCount(): negative count %d", count);
		count = 0;
	}

	array->ensureCapacity(count);
	array->_count = count;
	return result;
}

bool Persist::persistAvoidEntryRange(AvoidEntry *first, AvoidEntry *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;

	for (AvoidEntry *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);
		if (!current->persist(this, key.c_str()))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistLaserDataRange(const char *name, LaserData *first, LaserData *last, int32 kind) {
	PersistScope scope(this, name, kind);
	bool result = persistLaserDataElements(first, last, &scope);
	return result;
}

bool Persist::persistLaserDataElements(LaserData *first, LaserData *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;

	for (LaserData *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);
		if (!current->persist(this, key.c_str()))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistVectorElements(BackgroundSheep *first, BackgroundSheep *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;

	for (BackgroundSheep *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);
		if (!current->persist(this, key.c_str()))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistAutoSpriteArray(const char *name, GAutoSprite *first, GAutoSprite *last, int32 kind) {
	PersistScope scope(this, name, kind);
	bool result = persistAutoSpriteElements(first, last, &scope);
	return result;
}

bool Persist::persistAutoSpriteElements(GAutoSprite *first, GAutoSprite *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;

	for (GAutoSprite *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);
		if (!current->persist(this, key.c_str()))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistSearchDialogEntryRange(SearchDialogEntry *first, SearchDialogEntry *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;

	for (SearchDialogEntry *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);
		if (!current->persist(this, key.c_str()))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistSearchScoreEntryRange(SearchScoreEntry *first, SearchScoreEntry *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;

	for (SearchScoreEntry *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);
		if (!current->persist(this, key.c_str()))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistNotifyQueueCount(Common::Array<Common::Pair<int, int> > *queue, const PersistScope *scope) {
	int32 count = queue->size();
	Common::String key = scope->getName() + "-count";
	bool result;

	if (_isTextFormat)
		result = persistIntText(key.c_str(), &count, &count);
	else
		result = persistBinary(key.c_str(), &count, 4);

	if (count < 0) {
		warning("Persist::persistNotifyQueueCount(): negative count %d", count);
		count = 0;
	}

	queue->resize(count);
	return result;
}

bool Persist::persistNotifyQueueElements(Common::Pair<int, int> *first, Common::Pair<int, int> *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;

	for (Common::Pair<int, int> *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);
		Notify notify(current->first, current->second);
		if (!notify.persistWithoutAutoSend(this, key.c_str()))
			result = false;

		current->first = notify.getTarget();
		current->second = notify.getCode();
		index++;
	}

	return result;
}

} // End of namespace Gk3
