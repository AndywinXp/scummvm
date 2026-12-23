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

#ifndef GK3_SIDNEY_EMAIL_BUTTONS_H
#define GK3_SIDNEY_EMAIL_BUTTONS_H

#include "gk3/interface/appearance_util.h"
#include "gk3/interface/parent_control.h"
#include "gk3/sidney/sidney_button.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class Persist;
class SidneyEMailScreen;

class EMailButtons : public ParentControl {
public:
	EMailButtons();
	explicit EMailButtons(int dynamicCtor);
	~EMailButtons() override;

	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;
	void draw(int surface, const RectList *clip) override;

	void build();
	void setButtonActive(int index, bool active);
	void setSidneyText(ConfigFile *sidneyText);
	void setNotifyee(SidneyEMailScreen *screen);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(EMailButtons *object, Persist *persist, int version);
	static EMailButtons *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	SidneyButton _nextButton;
	SidneyButton _previousButton;
	SidneyButton _replyButton;
	SidneyButton _composeButton;
	SidneyButton _printButton;
	SidneyButton _exitButton;
	SidneyEMailScreen *_notifyee;
	ConfigFile *_sidneyFile;
	AppearanceUtil _appearance;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_EMAIL_BUTTONS_H
