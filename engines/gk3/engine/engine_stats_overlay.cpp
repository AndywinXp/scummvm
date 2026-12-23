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

#include "common/system.h"
#include "common/ustr.h"
#include "graphics/font.h"
#include "graphics/fontman.h"
#include "graphics/pixelformat.h"
#include "graphics/surface.h"

#include "gk3/gk3.h"
#include "gk3/graphics/g_scene_sw.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/soft_raster_state.h"

namespace Gk3 {

Rect Gk3Engine::drawTextOnSprite(int spriteHandle, const char *text, const Point *position, uint32 color, uint32 backColor) {
	GSprite *sprite = getSpriteObject(spriteHandle);
	GSurface *surface = sprite->getSurface();
	const Graphics::Font *font = FontMan.getFontByUsage(Graphics::FontManager::kConsoleFont);
	int32 width = font->getStringWidth(text);
	int32 height = font->getFontHeight();
	Rect result(position->x, position->y, position->x + width, position->y + height);

	if (backColor != 0xFF00FF)
		surface->fillRect(backColor, &result, nullptr);

	Graphics::Surface target;
	Graphics::PixelFormat format(2, 5, 6, 5, 0, 11, 5, 0, 0);

	target.init(surface->getWidth(), surface->getHeight(), surface->getPitch(), sprite->lockBits(), format);
	font->drawString(&target, text, position->x, position->y, width, format.RGBToColor(color & 0xFF, (color >> 8) & 0xFF, (color >> 16) & 0xFF));
	sprite->unlockBits();
	return result;
}

Rect Gk3Engine::updateFpsDisplay() {
	int32 time = getTime();

	_fpsSampleFrames++;

	if (time - _fpsSampleTime > 500) {
		int32 elapsed = time - _fpsSampleTime;

		_fpsSampleTime = time;

		double sample = (double)_fpsSampleFrames * 1000.0;

		_fpsSampleFrames = 0;
		_smoothedFps = (float)((sample / (double)elapsed + _smoothedFps) * 0.5);
	}

	Rect result(0, 0, 0, 0);

	if (_smoothedFps != -1.0f) {
		Common::String text;

		if (_softwareRenderer) {
			SoftRasterState *raster = getRasterState();

			text = Common::String::format("%.1f fps, %d surfs built, %d/%d tris, surf cache %d", _smoothedFps, raster->statSurfacesBuilt, raster->statTrianglesDrawn, raster->statTrianglesSubmitted, (int32)_sceneSWState->surfaceCacheBytes);
		} else {
			SoftRasterState *raster = getRasterState();

			text = Common::String::format("%.1f fps, %d/%d tris", _smoothedFps, raster->statTrianglesDrawn, raster->statTrianglesSubmitted);
		}

		if (_displayConfig.fullScreen) {
			const Point origin(0, 0);

			result = drawTextOnSprite(_primarySprite, text.c_str(), &origin, 0xFFFFFF, 0);
		} else {
			g_system->setWindowCaption(Common::U32String(text));
		}
	}

	return result;
}

} // End of namespace Gk3
