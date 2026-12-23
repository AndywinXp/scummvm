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

#ifndef GK3_SIDNEY_ARCADIA_YES_NO_BOX_H
#define GK3_SIDNEY_ARCADIA_YES_NO_BOX_H

#include "common/str.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/text_box.h"
#include "gk3/interface/text_control.h"
#include "gk3/sidney/sidney_button.h"
#include "gk3/sidney/sidney_control.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class MouseTrap;
class Persist;
class SidneyFile;
class SidneyTranslateScreen;

class ArcadiaYesNoBox : public ParentControl, public GNotifyTarget {
public:
	ArcadiaYesNoBox();
	explicit ArcadiaYesNoBox(int dynamicCtor);
	~ArcadiaYesNoBox() override;

	void onNotifyTarget(int code) override;
	void setVisible(bool visible) override;
	void hide() override;

	void setup();
	void setSubject(const Common::String &text);
	void setQuestion(const Common::String &text);
	void setParent(SidneyTranslateScreen *parent);
	void setConfigFile(ConfigFile *file);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ArcadiaYesNoBox *object, Persist *persist, int version);
	static ArcadiaYesNoBox *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	Common::String _fontStr;
	SidneyControl _background;
	TextBox _subjectText;
	TextControl _questionText;
	SidneyButton _yesButton;
	SidneyButton _noButton;
	SidneyFile *_file;
	SidneyTranslateScreen *_parent;
	ConfigFile *_sidneyFile;
	MouseTrap *_trap;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_ARCADIA_YES_NO_BOX_H
