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

#ifndef GK3_SIDNEY_LANGUAGE_CHOOSER_H
#define GK3_SIDNEY_LANGUAGE_CHOOSER_H

#include "common/str.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/interface/appearance_util.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/text_box.h"
#include "gk3/sidney/sidney_button.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class MouseTrap;
class Persist;

class LanguageChooser : public ParentControl, public GNotifyTarget {
public:
	LanguageChooser();
	explicit LanguageChooser(int dynamicCtor);
	~LanguageChooser() override;

	void onNotifyTarget(int code) override;
	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;
	void draw(int surface, const RectList *clip) override;
	void setVisible(bool visible) override;
	void hide() override;

	void setup(GNotifyTarget *target, ParentControl *owner);
	void setMessageCentered(bool centered);
	void setMessage(const Common::String &message);
	void setConfigFile(ConfigFile *file);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(LanguageChooser *object, Persist *persist, int version);
	static LanguageChooser *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	SidneyButton _frenchButton;
	SidneyButton _englishButton;
	SidneyButton _latinButton;
	TextBox _textBox;
	Common::String _message;
	AppearanceUtil _appearance;
	ConfigFile *_sidneyFile;
	int32 _hMargin;
	int32 _vMargin;
	int32 _width;
	MouseTrap *_trap;
	ParentControl *_owner;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_LANGUAGE_CHOOSER_H
