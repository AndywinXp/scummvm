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
#include "gk3/interface/tool_tip_spec.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

ToolTipSpec::ToolTipSpec() : _font(nullptr), _debugFont(nullptr) {
}

ToolTipSpec::ToolTipSpec(const ToolTipSpec &other) : _font(other._font), _text(other._text), _debugFont(other._debugFont), _extraText(other._extraText) {
}

ToolTipSpec::ToolTipSpec(int dynamicCtor) : _font(nullptr), _debugFont(nullptr) {
}

ToolTipSpec::~ToolTipSpec() {
}

ToolTipSpec &ToolTipSpec::operator=(const ToolTipSpec &other) {
	_font = other._font;
	_text = other._text;
	_debugFont = other._debugFont;
	_extraText = other._extraText;
	return *this;
}

ToolTipSpec *ToolTipSpec::createInstance() {
	return new ToolTipSpec(0);
}

void ToolTipSpec::serializeFieldsCallback(ToolTipSpec *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ToolTipSpec::serializeFields(Persist *persist, int version) {
	Gk3Engine::persistFont(persist, "mFont", &_font);
	Persist::persistString(persist, "mText", &_text);

	if (Gk3Engine::isDeveloperMode()) {
		Gk3Engine::persistFont(persist, "mDebugFont", &_debugFont);
		Persist::persistString(persist, "mDebugText", &_extraText);
	}
}

void ToolTipSpec::clear() {
	_font = nullptr;
	_text.clear();
	_debugFont = nullptr;
	_extraText.clear();
}

bool ToolTipSpec::hasSameFontAndText(const ToolTipSpec *other) const {
	if (_font != other->_font)
		return false;

	return Gk3Engine::stringsEqual(_text.c_str(), other->_text.c_str(), Gk3Engine::kNoStringLimit);
}

bool ToolTipSpec::hasText() const {
	if (_text.empty())
		return !_extraText.empty();

	return true;
}

} // End of namespace Gk3
