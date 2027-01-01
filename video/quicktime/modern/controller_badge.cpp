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

#include "video/quicktime/modern/controller_badge.h"

#include "common/endian.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The module and the number of the icon in the pack: the release keeps it as a colour icon of its
// resource file
const char *const kBadgeModule = "cicn";
const uint16 kBadgeId = 46353;

} // End of anonymous namespace

ControllerBadge::ControllerBadge(Version version, const ResourcePack *resources) : _width(0), _height(0) {
	if (!resources)
		return;

	byte palette[256 * 3];
	Graphics::Surface *icon = resources->loadSurface(version, kBadgeModule, ResourcePack::kIcon, kBadgeId, palette);
	if (!icon)
		return;

	_width = icon->w;
	_height = icon->h;
	_pixels.resize(_width * _height);

	bool any = false;
	for (int y = 0; y < _height; y++) {
		for (int x = 0; x < _width; x++) {
			uint32 word;
			if (icon->format.bytesPerPixel == 1) {
				const byte index = *(const byte *)icon->getBasePtr(x, y);
				word = 0xFF000000u | (palette[index * 3] << 16) | (palette[index * 3 + 1] << 8) | palette[index * 3 + 2];
			} else {
				byte alpha, red, green, blue;
				icon->format.colorToARGB(*(const uint32 *)icon->getBasePtr(x, y), alpha, red, green, blue);
				word = ((uint32)alpha << 24) | (red << 16) | (green << 8) | blue;
			}

			_pixels[y * _width + x] = word;
			if ((word >> 24) == 0)
				continue;

			if (!any) {
				_bounds = Common::Rect(x, y, x + 1, y + 1);
				any = true;
			} else {
				_bounds.extend(Common::Rect(x, y, x + 1, y + 1));
			}
		}
	}

	icon->free();
	delete icon;
}

bool ControllerBadge::inMask(int x, int y) const {
	if (x < 0 || y < 0 || x >= _width || y >= _height)
		return false;

	return (_pixels[y * _width + x] >> 24) != 0;
}

void ControllerBadge::draw(Graphics::ManagedSurface &surface, const Common::Point &origin, bool inverted) const {
	Common::Rect area(origin.x, origin.y, origin.x + _width, origin.y + _height);
	area.clip(Common::Rect(surface.w, surface.h));

	for (int y = area.top; y < area.bottom; y++) {
		for (int x = area.left; x < area.right; x++) {
			const uint32 word = _pixels[(y - origin.y) * _width + (x - origin.x)];
			if ((word >> 24) == 0)
				continue;

			byte red = (byte)(word >> 16);
			byte green = (byte)(word >> 8);
			byte blue = (byte)word;
			if (inverted) {
				red = ~red;
				green = ~green;
				blue = ~blue;
			}

			const uint32 pixel = surface.format.RGBToColor(red, green, blue);
			byte *destination = (byte *)surface.getBasePtr(x, y);
			switch (surface.format.bytesPerPixel) {
			case 1:
				*destination = (byte)pixel;
				break;
			case 2:
				*(uint16 *)destination = (uint16)pixel;
				break;
			case 3:
				WRITE_UINT24(destination, pixel);
				break;
			default:
				*(uint32 *)destination = pixel;
				break;
			}
		}
	}
}

} // End of namespace QuickTimeModern
