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

#ifndef GK3_SIDNEY_ID_MAKER_H
#define GK3_SIDNEY_ID_MAKER_H

#include "gk3/interface/button.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/sprite_control.h"
#include "gk3/sidney/sidney_button.h"
#include "gk3/sidney/sidney_control.h"
#include "gk3/sidney/sidney_text_control.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class Persist;
class SidneyMakeIDScreen;
class SidneyMgr;

class IDMaker : public ParentControl {
public:
	IDMaker();
	explicit IDMaker(int dynamicCtor);
	~IDMaker() override;

	void setup();
	void setJob(int job);
	void selectGabriel();
	void selectGrace();
	void printId();
	void setParent(SidneyMakeIDScreen *parent);

	void draw(int surface, const RectList *clip) override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(IDMaker *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static IDMaker *createInstance();
	static ClassInfo *initClassInfo();

private:
	uint32 _name;
	SidneyTextControl _jobText;
	SidneyTextControl _selectText;
	SidneyControl _backgroundPanel;
	SidneyControl _leftPanel;
	SidneyControl _rightPanel;
	SidneyButton _printButton;
	Button _gabrielButton;
	Button _graceButton;
	SpriteControl _portraitSprite;
	SpriteControl _bracketSprite;
	SidneyMakeIDScreen *_parent;
	ConfigFile *_sidneyFile;
	SidneyMgr *_sidneyMgr;
	int _curJob;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_ID_MAKER_H
