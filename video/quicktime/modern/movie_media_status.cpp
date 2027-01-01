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

#include "video/quicktime/modern/movie_media.h"

#include "graphics/managed_surface.h"

#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/runtime.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The icon is 24 by 24 pixels, and the text starts at its right; the box has room for it 6 pixels from its left and 4 from its top
const int kIconSize = 24;
const int kIconLeft = 6;
const int kIconTop = 4;

// The pixel that stands for a colour of 16 bits a channel in a picture: the colour of the format, or the nearest of the palette
uint32 pixelOf(const Graphics::PixelFormat &format, const byte *palette, const uint16 *color) {
	const byte red = (byte)(color[0] >> 8);
	const byte green = (byte)(color[1] >> 8);
	const byte blue = (byte)(color[2] >> 8);

	if (format.bytesPerPixel > 1)
		return format.RGBToColor(red, green, blue);

	uint best = 0;
	uint bestDistance = 0xFFFFFFFFu;
	for (uint i = 0; i < 256; i++) {
		const int dr = (int)palette[i * 3] - red;
		const int dg = (int)palette[i * 3 + 1] - green;
		const int db = (int)palette[i * 3 + 2] - blue;
		const uint distance = (uint)(dr * dr + dg * dg + db * db);
		if (distance < bestDistance) {
			bestDistance = distance;
			best = i;
		}
	}

	return best;
}

} // End of anonymous namespace

// The box that stands for a movie that cannot be shown: three black frames, the colour of the movie inside them, and the text.
// The picture is made as large as the track and goes through the matrix and the clip of the track like the picture of a movie.
void MovieMediaHandler::drawStatusMessage(Layer *target, const Common::String &text, const uint16 *backColor, int16 frame) {
	const Common::Rect area = trackRectangle();
	if (area.isEmpty() || !area.isValidRect())
		return;

	Compositor &compositor = host().compositor();
	Layer *box = compositor.newLayer(area, compositor.display().frameFormat());
	if (!box)
		return;

	if (box->surface().format.bytesPerPixel == 1)
		box->setPalette(compositor.palette(), 256, 0);

	// The colour of a box that has none of its own is a light grey
	static const uint16 kDefaultColor[3] = {0xC0C0, 0xC0C0, 0xC0C0};
	static const uint16 kBlack[3] = {0, 0, 0};
	Graphics::ManagedSurface &surface = box->surface();
	const uint32 background = pixelOf(surface.format, compositor.palette(), backColor ? backColor : kDefaultColor);
	const uint32 black = pixelOf(surface.format, compositor.palette(), kBlack);

	Common::Rect rect = area;
	for (int i = 0; i < 3; i++) {
		surface.frameRect(rect, black);
		rect.grow(-1);
	}

	surface.fillRect(rect, background);

	// The text starts at the right of the icon
	rect.grow(-4);
	const Common::Rect icon(area.left + kIconLeft, area.top + kIconTop, area.left + kIconLeft + kIconSize, area.top + kIconTop + kIconSize);
	rect.left += kIconSize;

	WiredHost *wiredHost = _runtime ? _runtime->wiredHost() : nullptr;
	if (wiredHost && !rect.isEmpty())
		wiredHost->drawStatusBox(surface, rect, icon, text, background, frame);

	const Matrix matrix = placeMatrix(target);
	const bool ownLayer = target && target != compositor.composite();
	const Matte *matte = !ownLayer && host().matte() && !host().matte()->isEmpty() ? host().matte() : nullptr;
	compositor.drawImage(*box, area, matrix, ownLayer ? nullptr : host().displayClip(), matte, ownLayer ? GraphicsMode() : host().graphicsMode(), target);
	compositor.releaseLayer(box);
}

} // End of namespace QuickTimeModern
