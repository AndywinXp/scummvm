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

#include "gk3/gk3.h"
#include "gk3/anim/anim_sequence.h"
#include "gk3/interface/cursor_mgr.h"
#include "gk3/interface/cursor_spec.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

const char *const CursorMgr::sPointSpecName = "c_point";
const char *const CursorMgr::sWaitSpecName = "c_wait";

CursorSpecArray::CursorSpecArray() : PtrArray(20) {
}

CursorSpecArray::~CursorSpecArray() {
	if (getOwnsItems())
		deleteAll();
}

void CursorSpecArray::deleteItem(void *item) {
	delete static_cast<CursorSpec *>(item);
}

CursorMgr::CursorMgr() {
	setAutoDeleteSpecs();
}

CursorMgr::CursorMgr(int dynamicCtor) {
	setAutoDeleteSpecs();
}

CursorMgr::~CursorMgr() {
	if (_cursorSpecs.getOwnsItems())
		_cursorSpecs.deleteAll();
}

CursorMgr *CursorMgr::createInstance() {
	return new CursorMgr(0);
}

void CursorMgr::serializeFieldsCallback(CursorMgr *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void CursorMgr::serializeFields(Persist *persist, int version) {
	persist->persistPtrArray("mCursorSpecs", &_cursorSpecs, false);
}

void CursorMgr::setAutoDeleteSpecs() {
	_cursorSpecs.setOwnsItems(true);
}

CursorSpec *CursorMgr::getSpec(const char *name, int addRef) {
	if (!name || !*name)
		name = sPointSpecName;

	CursorSpec *spec = nullptr;

	for (int32 i = 0; i < _cursorSpecs.getCount(); i++) {
		CursorSpec *item = static_cast<CursorSpec *>(*_cursorSpecs.elementAt(i));
		if (Gk3Engine::stringsEqualIgnoreCase(item->_name.c_str(), name)) {
			spec = item;
			break;
		}
	}

	if (!spec) {
		spec = new CursorSpec(name);
		_cursorSpecs.add(spec);
	}

	if (addRef)
		spec->_sequence->forceLoad();

	return spec;
}

} // End of namespace Gk3
