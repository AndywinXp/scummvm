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
#include "gk3/config/config_file.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/hermetical_symbols.h"

namespace Gk3 {

HermeticalSymbols::HermeticalSymbols() : ParentControl(), _sidneyFile(nullptr) {
	addChildLast(&_file1Text, true);
	addChildLast(&_file2Text, true);
	addChildLast(&_symbol1Sprite, true);
	addChildLast(&_symbol2Sprite, true);
	addChildLast(&_symbol3Sprite, true);
	addChildLast(&_symbol4Sprite, true);
	addChildLast(&_file3Text, true);
	addChildLast(&_file4Text, true);
	addChildLast(&_file5Text, true);
	addChildLast(&_file6Text, true);
	addChildLast(&_file7Text, true);
	addChildLast(&_file8Text, true);
	addChildLast(&_file9Text, true);
}

HermeticalSymbols::HermeticalSymbols(int dynamicCtor) : ParentControl(dynamicCtor), _file1Text(dynamicCtor), _file2Text(dynamicCtor), _symbol1Sprite(dynamicCtor), _symbol2Sprite(dynamicCtor), _symbol3Sprite(dynamicCtor), _symbol4Sprite(dynamicCtor), _file3Text(dynamicCtor), _file4Text(dynamicCtor), _file5Text(dynamicCtor), _file6Text(dynamicCtor), _file7Text(dynamicCtor), _file8Text(dynamicCtor), _file9Text(dynamicCtor), _sidneyFile(nullptr) {
}

HermeticalSymbols::~HermeticalSymbols() {
}

HermeticalSymbols *HermeticalSymbols::createInstance() {
	return new HermeticalSymbols(0);
}

void HermeticalSymbols::serializeFieldsCallback(HermeticalSymbols *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void HermeticalSymbols::serializeFields(Persist *persist, int version) {
	persist->comment("member: type=%s, owner type=%s", "TextControl", "HermeticalSymbols");
	persist->comment("member: type=%s, owner type=%s", "TextControl", "HermeticalSymbols");
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "HermeticalSymbols");
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "HermeticalSymbols");
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "HermeticalSymbols");
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "HermeticalSymbols");
	persist->comment("member: type=%s, owner type=%s", "TextControl", "HermeticalSymbols");
	persist->logMember(this, ClassInfo::findByName("HermeticalSymbols"), &_file4Text, ClassInfo::findByName("TextControl"));
	persist->logMember(this, ClassInfo::findByName("HermeticalSymbols"), &_file5Text, ClassInfo::findByName("TextControl"));
	persist->logMember(this, ClassInfo::findByName("HermeticalSymbols"), &_file6Text, ClassInfo::findByName("TextControl"));
	persist->logMember(this, ClassInfo::findByName("HermeticalSymbols"), &_file7Text, ClassInfo::findByName("TextControl"));
	persist->comment("member: type=%s, owner type=%s", "TextControl", "HermeticalSymbols");
	persist->logMember(this, ClassInfo::findByName("HermeticalSymbols"), &_file9Text, ClassInfo::findByName("TextControl"));
	persist->persistInstanceReference("mpSidneyFile", (void **)&_sidneyFile, ClassInfo::findByName("ConfigFile"));
}

void HermeticalSymbols::setSidneyFile(ConfigFile *sidneyFile) {
	_sidneyFile = sidneyFile;
}

void HermeticalSymbols::setup() {
	Rect rect(0, 0, 320, 400);

	setRect(&rect);
	_file1Text.setFont(g_engine->getFontMgr()->getFont("sid_text_14"));
	_file1Text.setText(_sidneyFile->getString("HermFile1", "").c_str());

	Point position(10, 10);

	_file1Text.moveTo(&position);
	_file1Text.setVisible(true);
	_file2Text.setFont(g_engine->getFontMgr()->getFont("sid_text_14"));
	_file2Text.setText(_sidneyFile->getString("HermFile2", "").c_str());

	int32 firstTextHeight = _file1Text.getRect().bottom - _file1Text.getRect().top;

	position.x += 14;
	position.y += 2 * firstTextHeight;
	_file2Text.moveTo(&position);
	_file2Text.setVisible(true);

	Point origin(0, 0);
	int symbolHandle = g_engine->getSprite("sid_symb_1", 0, 0);

	g_engine->setSpriteTransparent(symbolHandle, 1);
	_symbol1Sprite.setSprite(&origin, symbolHandle);
	position.x += 14;
	position.y += _file1Text.getRect().bottom - _file1Text.getRect().top;
	_symbol1Sprite.moveTo(&position);
	_symbol1Sprite.setVisible(true);

	int32 symbolHeight = _symbol1Sprite.getRect().bottom - _symbol1Sprite.getRect().top;
	int32 secondTextHeight = _file2Text.getRect().bottom - _file2Text.getRect().top;
	int32 symbolWidth = _symbol1Sprite.getRect().right - _symbol1Sprite.getRect().left;

	origin = Point(0, 0);
	_symbol2Sprite.setSprite(&origin, g_engine->getSprite("sid_symb_2", 0, 0));
	position.y = position.y + symbolHeight - 10;
	_symbol2Sprite.moveTo(&position);
	_symbol2Sprite.setVisible(true);
	origin = Point(0, 0);
	_symbol3Sprite.setSprite(&origin, g_engine->getSprite("sid_symb_3", 0, 0));
	position.y = position.y + symbolHeight - 10;
	_symbol3Sprite.moveTo(&position);
	_symbol3Sprite.setVisible(true);
	origin = Point(0, 0);
	_symbol4Sprite.setSprite(&origin, g_engine->getSprite("sid_symb_4", 0, 0));
	position.y = position.y + symbolHeight - 20;
	_symbol4Sprite.moveTo(&position);
	_symbol4Sprite.setVisible(true);
	_file3Text.setFont(g_engine->getFontMgr()->getFont("sid_text_14"));
	_file3Text.setText(_sidneyFile->getString("HermFile3", "").c_str());
	position.x += symbolWidth + 14;

	int32 textOffset = (symbolHeight - secondTextHeight) / 2;

	position.y = textOffset + _symbol1Sprite.getRect().top;
	_file3Text.moveTo(&position);
	_file3Text.setVisible(true);
	_file4Text.setFont(g_engine->getFontMgr()->getFont("sid_text_14"));
	_file4Text.setText(_sidneyFile->getString("HermFile4", "").c_str());
	position.y = textOffset + _symbol2Sprite.getRect().top;
	_file4Text.moveTo(&position);
	_file4Text.setVisible(true);
	_file5Text.setFont(g_engine->getFontMgr()->getFont("sid_text_14"));
	_file5Text.setText(_sidneyFile->getString("HermFile5", "").c_str());
	position.y = textOffset + _symbol3Sprite.getRect().top;
	_file5Text.moveTo(&position);
	_file5Text.setVisible(true);
	_file6Text.setFont(g_engine->getFontMgr()->getFont("sid_text_14"));
	_file6Text.setText(_sidneyFile->getString("HermFile6", "").c_str());
	position.y = textOffset + _symbol4Sprite.getRect().top;
	_file6Text.moveTo(&position);
	_file6Text.setVisible(true);
	_file7Text.setFont(g_engine->getFontMgr()->getFont("sid_text_14"));
	_file7Text.setText(_sidneyFile->getString("HermFile7", "").c_str());
	position.x += 21;
	position.y += secondTextHeight + 4;
	_file7Text.moveTo(&position);
	_file7Text.setVisible(true);
	_file8Text.setFont(g_engine->getFontMgr()->getFont("sid_text_14"));
	_file8Text.setText(_sidneyFile->getString("HermFile8", "").c_str());
	position.y += secondTextHeight + 4;
	_file8Text.moveTo(&position);
	_file8Text.setVisible(true);
	_file9Text.setFont(g_engine->getFontMgr()->getFont("sid_text_14"));
	_file9Text.setText(_sidneyFile->getString("HermFile9", "").c_str());
	position.y += secondTextHeight + 4;
	_file9Text.moveTo(&position);
	_file9Text.setVisible(true);
}

} // End of namespace Gk3
