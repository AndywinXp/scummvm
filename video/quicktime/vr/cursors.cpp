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

#include "video/quicktime/vr/cursors.h"

namespace QuickTimeVr {

static const int kGrabberCursorCount = 2;
static const int kTiltCursorCount = 40;
static const int kJoystickCursorCount = 18;
static const int kZoomCursorCount = 7;

CursorRef resourceCursor(int32 resourceId) {
	CursorRef cursor;
	cursor.resourceId = resourceId;
	cursor.arrow = false;
	return cursor;
}

CursorRef arrowCursor() {
	return CursorRef();
}

CursorRef hotSpotCursor(QuickTime::OSType type, int32 customId, int phase) {
	if (customId != 0)
		return resourceCursor(customId);

	int firstOfType = 3;
	if (type == kHotSpotLink)
		firstOfType = 0;
	else if (type == kHotSpotUrl)
		firstOfType = 6;

	return resourceCursor(kCursorsHotSpot + firstOfType + phase);
}

CursorRef zoomCursor(int index) {
	return resourceCursor(kCursorsZoom + index);
}

CursorRef panoramaCursor(int index) {
	return resourceCursor(kCursorsPanorama + index);
}

static int absoluteValue(int value) {
	return value < 0 ? -value : value;
}

int panoramaDragCursorIndex(int deltaH, int deltaV, uint32 status) {
	int index = 0;

	// A drag that is mostly sideways, up to a slope of 24 to 1, has a horizontal arrow.
	if (deltaH != 0 && absoluteValue(10 * deltaV / deltaH) < 240) {
		index = deltaH > 0 ? 1 : 3;
		if ((status & (kLimitPanHigh | kLimitPanLow)) != 0)
			index++;
	}

	// A drag that is mostly up or down turns the arrow into a vertical or a diagonal one.
	if (deltaV != 0 && absoluteValue(10 * deltaH / deltaV) < 240) {
		index = index + index + (deltaV >= 0 ? 15 : 5);
		if ((status & (kLimitTiltHigh | kLimitTiltLow)) != 0)
			index++;
	}

	return index + 1;
}

int tiltCursorBase(float tilt) {
	double value = tilt;

	if (value > 1.36135681655558)
		return 2;

	if (value > 0.9773843811168267)
		return 4;

	if (value > 0.5934119456780733)
		return 6;

	if (value > 0.19198621771937668)
		return 8;

	if (value > -0.19198621771937668)
		return 10;

	if (value > -0.5934119456780733)
		return 12;

	if (value > -0.9773843811168267)
		return 14;

	if (value > -1.36135681655558)
		return 16;

	return 18;
}

bool objectCursor(int kind, int index, CursorRef &cursor) {
	switch (kind) {
	case kObjectCursorGrabber:
		if (index < 0 || index >= kGrabberCursorCount)
			return false;

		cursor = resourceCursor(kCursorsGrabber + index);
		return true;
	case kObjectCursorTilt:
		if (index < 0 || index >= kTiltCursorCount)
			return false;

		cursor = resourceCursor(kCursorsTilt + index);
		return true;
	case kObjectCursorJoystick:
		if (index < 0 || index >= kJoystickCursorCount)
			return false;

		cursor = resourceCursor(kCursorsJoystick + index);
		return true;
	case kObjectCursorAbsolute:
		if (index != 0)
			return false;

		cursor = resourceCursor(kCursorsAbsolute);
		return true;
	case kObjectCursorZoom:
		if (index < 0) {
			cursor = arrowCursor();
			return true;
		}

		if (index >= kZoomCursorCount)
			return false;

		cursor = zoomCursor(index);
		return true;
	default:
		break;
	}

	return false;
}

} // End of namespace QuickTimeVr
