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

#include "video/quicktime/vr/legacy_player.h"

#include "common/keyboard.h"

namespace QuickTimeVr {

LegacyPlayerBase::LegacyPlayerBase(const PlayerOptions &options, const char *cursorModule) : _options(options), _host(options.host),
		_units(kUnitsDegrees), _keysEnabled(false), _cursorSet(new CursorSet(options.resources, options.version, cursorModule)) {
}

const Graphics::Cursor *LegacyPlayerBase::cursorImage(const CursorRef &cursor) {
	return _cursorSet->find(cursor);
}

void LegacyPlayerBase::getViewCenter(float &x, float &y) const {
	x = 0.0f;
	y = 0.0f;
}

int32 LegacyPlayerBase::fixedAngle(float angle) const {
	if (_units == kUnitsRadians)
		return legacyRadiansToFixed((double)angle);

	return ftol32((double)angle * 65536.0);
}

float LegacyPlayerBase::hostAngle(int32 fixed) const {
	if (_units == kUnitsRadians)
		return (float)(legacyFixedToRadians(fixed));

	return (float)((double)fixed * 1.52587890625e-05);
}

uint32 LegacyPlayerBase::milliseconds() const {
	return (uint32)(_host->microseconds() / 1000);
}

bool LegacyPlayerBase::shiftHeld() const {
	return (_host->modifiers() & Common::KBD_SHIFT) != 0;
}

bool LegacyPlayerBase::controlHeld() const {
	return (_host->modifiers() & Common::KBD_CTRL) != 0;
}

void LegacyPlayerBase::setCursor(int32 resourceId) {
	CursorRef cursor;
	cursor.resourceId = resourceId;
	cursor.arrow = false;
	if (cursor.resourceId != _cursor.resourceId || cursor.arrow != _cursor.arrow) {
		_cursor = cursor;
		_host->cursorChanged(_cursor);
	}
}

void LegacyPlayerBase::restoreCursor(const CursorRef &cursor) {
	if (cursor.resourceId != _cursor.resourceId || cursor.arrow != _cursor.arrow) {
		_cursor = cursor;
		_host->cursorChanged(_cursor);
	}
}

void LegacyPlayerBase::setArrowCursor() {
	if (!_cursor.arrow) {
		_cursor = CursorRef();
		_host->cursorChanged(_cursor);
	}
}

void LegacyPlayerBase::setNoCursor() {
	if (_cursor.arrow || _cursor.resourceId != 0) {
		_cursor.arrow = false;
		_cursor.resourceId = 0;
		_host->cursorChanged(_cursor);
	}
}

} // End of namespace QuickTimeVr
