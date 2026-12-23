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

#ifndef GK3_SIDNEY_HERMETICAL_SYMBOLS_H
#define GK3_SIDNEY_HERMETICAL_SYMBOLS_H

#include "gk3/interface/parent_control.h"
#include "gk3/interface/sprite_control.h"
#include "gk3/interface/text_control.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class Persist;

class HermeticalSymbols : public ParentControl {
public:
	HermeticalSymbols();
	explicit HermeticalSymbols(int dynamicCtor);
	~HermeticalSymbols() override;

	void setup();
	void setSidneyFile(ConfigFile *sidneyFile);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(HermeticalSymbols *object, Persist *persist, int version);
	static HermeticalSymbols *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	TextControl _file1Text;
	TextControl _file2Text;
	SpriteControl _symbol1Sprite;
	SpriteControl _symbol2Sprite;
	SpriteControl _symbol3Sprite;
	SpriteControl _symbol4Sprite;
	TextControl _file3Text;
	TextControl _file4Text;
	TextControl _file5Text;
	TextControl _file6Text;
	TextControl _file7Text;
	TextControl _file8Text;
	TextControl _file9Text;
	ConfigFile *_sidneyFile;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_HERMETICAL_SYMBOLS_H
