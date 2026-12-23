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

#ifndef GK3_SIDNEY_EMAIL_INFO_H
#define GK3_SIDNEY_EMAIL_INFO_H

#include "gk3/interface/appearance_util.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/sprite_control.h"
#include "gk3/interface/text_control.h"
#include "gk3/sidney/sidney_text_control.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class Persist;

class EMailInfo : public ParentControl {
public:
	EMailInfo();
	explicit EMailInfo(int dynamicCtor);
	~EMailInfo() override;

	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;
	void draw(int surface, const RectList *clip) override;

	void build();
	void showEMail(ConfigFile *emailText);
	void setSidneyText(ConfigFile *sidneyText);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(EMailInfo *object, Persist *persist, int version);
	static EMailInfo *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	SpriteControl _logoControl;
	TextControl _fromLabel;
	TextControl _toLabel;
	TextControl _ccLabel;
	TextControl _subjectLabel;
	SidneyTextControl _fromText;
	SidneyTextControl _toText;
	SidneyTextControl _ccText;
	SidneyTextControl _subjectText;
	SidneyTextControl _dateText;
	ConfigFile *_sidneyFile;
	AppearanceUtil _appearance;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_EMAIL_INFO_H
