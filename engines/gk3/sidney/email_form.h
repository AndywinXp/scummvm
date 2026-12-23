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

#ifndef GK3_SIDNEY_EMAIL_FORM_H
#define GK3_SIDNEY_EMAIL_FORM_H

#include "gk3/interface/parent_control.h"
#include "gk3/sidney/email_buttons.h"
#include "gk3/sidney/email_info.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class EMailText;
class Persist;
class SidneyEMailScreen;

class EMailForm : public ParentControl {
public:
	EMailForm();
	explicit EMailForm(int dynamicCtor);
	~EMailForm() override;

	void draw(int surface, const RectList *clip) override;

	void build();
	void showEMail(ConfigFile *emailText);
	void enableButton(int index);
	void disableButton(int index);
	void setParent(SidneyEMailScreen *screen);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(EMailForm *object, Persist *persist, int version);
	static EMailForm *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	EMailInfo _info;
	EMailText *_emailText;
	EMailButtons _buttons;
	SidneyEMailScreen *_parent;
	ConfigFile *_sidneyFile;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_EMAIL_FORM_H
