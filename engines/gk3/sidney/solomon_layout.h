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

#ifndef GK3_SIDNEY_SOLOMON_LAYOUT_H
#define GK3_SIDNEY_SOLOMON_LAYOUT_H

#include "gk3/interface/parent_control.h"
#include "gk3/interface/text_box.h"
#include "gk3/interface/text_control.h"
#include "gk3/sidney/sidney_control.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class Persist;

class SolomonLayout : public ParentControl {
public:
	SolomonLayout();
	explicit SolomonLayout(int dynamicCtor);
	~SolomonLayout() override;

	void setup();
	void setSidneyFile(ConfigFile *sidneyFile);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SolomonLayout *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static SolomonLayout *createInstance();
	static ClassInfo *initClassInfo();

private:
	TextControl _solomonText1;
	TextControl _solomonText2;
	TextControl _solomonText3;
	TextBox _row1Body;
	TextControl _solomonText5;
	TextControl _solomonText6;
	TextBox _row2Body;
	TextControl _solomonText8;
	TextControl _solomonText9;
	TextBox _row3Body;
	SidneyControl _rowFrame1;
	SidneyControl _rowFrame2;
	SidneyControl _rowFrame3;
	ConfigFile *_sidneyFile;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SOLOMON_LAYOUT_H
