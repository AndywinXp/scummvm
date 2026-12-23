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
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const char *const kDefaultFontName = "f_arial_t12";

FontMgr::FontMgr() {
}

FontMgr::~FontMgr() {
	for (uint32 i = 0; i < _fonts.size(); i++)
		delete _fonts[i];
}

Font *FontMgr::getFont(const char *name) {
	if (!name || !*name)
		name = kDefaultFontName;

	for (uint32 i = 0; i < _fonts.size(); i++) {
		if (Gk3Engine::stringsEqualIgnoreCase(_fonts[i]->getName().c_str(), name))
			return _fonts[i];
	}

	Font *font = new Font(name);

	_fonts.push_back(font);
	return font;
}

bool Gk3Engine::persistFont(Persist *persist, const char *name, Font **font) {
	Common::String fontName;

	if (persist->isSaving()) {
		const Common::String defaultName;

		if (*font)
			fontName = (*font)->getName();

		return Persist::persistString(persist, name, &fontName, &defaultName);
	}

	bool result = Persist::persistString(persist, name, &fontName);

	if (!fontName.empty())
		*font = g_engine->getFontMgr()->getFont(fontName.c_str());
	else
		*font = nullptr;

	return result;
}

} // End of namespace Gk3
