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

#include "common/ptr.h"
#include "common/system.h"
#include "common/util.h"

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

CursorImage::CursorImage() : _width(0), _height(0), _hotX(0), _hotY(0), _keyColor(0) {
	memset(_palette, 0, sizeof(_palette));
}

static const byte kPixelTransparent = 2;
static const byte kPixelInverts = 3;

CursorImage *CursorImage::create(const Graphics::Surface &surface, const byte *palette, int hotX, int hotY) {
	if (surface.w <= 0 || surface.h <= 0 || surface.w > 255 || surface.h > 255)
		return nullptr;

	Common::ScopedPtr<CursorImage> cursor(new CursorImage());

	cursor->_width = (uint16)surface.w;
	cursor->_height = (uint16)surface.h;
	cursor->_hotX = (uint16)CLIP(hotX, 0, surface.w - 1);
	cursor->_hotY = (uint16)CLIP(hotY, 0, surface.h - 1);
	cursor->_pixels.resize(surface.w * surface.h);
	cursor->_mask.resize(surface.w * surface.h);

	if (surface.format.bytesPerPixel == 1) {
		if (!palette)
			return nullptr;

		memcpy(cursor->_palette, palette, sizeof(cursor->_palette));
		cursor->_keyColor = kPixelTransparent;

		for (int y = 0; y < surface.h; y++) {
			const byte *row = (const byte *)surface.getBasePtr(0, y);

			for (int x = 0; x < surface.w; x++) {
				const byte pixel = row[x];
				byte mask = kCursorMaskOpaque;

				if (pixel == kPixelTransparent)
					mask = kCursorMaskTransparent;
				else if (pixel == kPixelInverts)
					mask = kCursorMaskInvert;

				cursor->_pixels[y * surface.w + x] = pixel;
				cursor->_mask[y * surface.w + x] = mask;
			}
		}

		return cursor.release();
	}

	if (surface.format.bytesPerPixel != 4)
		return nullptr;

	// A colour cursor: its colours become the palette, with the last entry for what is transparent
	Common::HashMap<uint32, int> indexes;
	uint colors = 0;

	cursor->_keyColor = 255;

	for (int y = 0; y < surface.h; y++) {
		const uint32 *row = (const uint32 *)surface.getBasePtr(0, y);

		for (int x = 0; x < surface.w; x++) {
			uint8 a, r, g, b;

			surface.format.colorToARGB(row[x], a, r, g, b);

			const int at = y * surface.w + x;

			if (a < 128) {
				cursor->_pixels[at] = cursor->_keyColor;
				cursor->_mask[at] = kCursorMaskTransparent;
				continue;
			}

			const uint32 key = ((uint32)r << 16) | ((uint32)g << 8) | b;
			int index;

			if (indexes.contains(key)) {
				index = indexes[key];
			} else {
				if (colors == 255)
					return nullptr;

				index = (int)colors++;
				indexes[key] = index;
				cursor->_palette[index * 3] = r;
				cursor->_palette[index * 3 + 1] = g;
				cursor->_palette[index * 3 + 2] = b;
			}

			cursor->_pixels[at] = (byte)index;
			cursor->_mask[at] = kCursorMaskOpaque;
		}
	}

	return cursor.release();
}

CursorSet::CursorSet(const QuickTime::ResourcePack *resources, QuickTime::Version release, const char *windowsModule)
	: _resources(resources), _release(release), _windowsModule(windowsModule ? windowsModule : "") {
}

CursorSet::~CursorSet() {
	for (Cache::iterator i = _cache.begin(); i != _cache.end(); ++i)
		delete i->_value;
}

CursorImage *CursorSet::load(int32 resourceId) const {
	if (!_resources)
		return nullptr;

	const char *module = "CURS";
	uint16 id = (uint16)resourceId;

	// The cursors of the Windows releases are asked for by the id of their group, a positive number
	if (resourceId > 0) {
		if (_windowsModule.empty())
			return nullptr;

		module = _windowsModule.c_str();
	}

	byte palette[256 * 3];
	int16 hotX = 0;
	int16 hotY = 0;

	memset(palette, 0, sizeof(palette));

	Graphics::Surface *surface = _resources->loadSurface(_release, module, QuickTime::ResourcePack::kCursor, id, palette);

	if (!surface)
		return nullptr;

	_resources->loadHotSpot(_release, module, id, hotX, hotY);

	CursorImage *image = CursorImage::create(*surface, palette, hotX, hotY);

	surface->free();
	delete surface;
	return image;
}

const Graphics::Cursor *CursorSet::find(const CursorRef &cursor) {
	if (cursor.arrow || cursor.resourceId == 0)
		return nullptr;

	Cache::iterator found = _cache.find(cursor.resourceId);

	if (found != _cache.end())
		return found->_value;

	CursorImage *image = load(cursor.resourceId);

	// A cursor that the pack does not have is remembered as missing, so that it is not looked up at
	// every move of the pointer
	_cache[cursor.resourceId] = image;
	return image;
}

} // End of namespace QuickTimeVr
