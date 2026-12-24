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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/config/config.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/screens.h"
#include "gk3/sidney/sidney_mgr.h"

namespace Gk3 {

SolomonLayout::SolomonLayout() : ParentControl(), _sidneyFile(nullptr) {
	ClassInfo::registerObject("SolomonLayout", this);
	addChildLast(&_solomonText1, true);
	addChildLast(&_solomonText2, true);
	addChildLast(&_solomonText3, true);
	addChildLast(&_row1Body, true);
	addChildLast(&_solomonText5, true);
	addChildLast(&_solomonText6, true);
	addChildLast(&_row2Body, true);
	addChildLast(&_solomonText8, true);
	addChildLast(&_solomonText9, true);
	addChildLast(&_row3Body, true);
	addChildLast(&_rowFrame1, true);
	addChildLast(&_rowFrame2, true);
	addChildLast(&_rowFrame3, true);
}

SolomonLayout::SolomonLayout(int dynamicCtor) : ParentControl(dynamicCtor), _solomonText1(dynamicCtor), _solomonText2(dynamicCtor), _solomonText3(dynamicCtor), _row1Body(dynamicCtor), _solomonText5(dynamicCtor), _solomonText6(dynamicCtor), _row2Body(dynamicCtor), _solomonText8(dynamicCtor), _solomonText9(dynamicCtor), _row3Body(dynamicCtor), _rowFrame1(dynamicCtor), _rowFrame2(dynamicCtor), _rowFrame3(dynamicCtor), _sidneyFile(nullptr) {
	ClassInfo::registerObject("SolomonLayout", this);
}

SolomonLayout::~SolomonLayout() {
	ClassInfo::unregisterObject("SolomonLayout", this);
}

ClassInfo *SolomonLayout::initClassInfo() {
	static const char *const parents[] = {"ParentControl"};

	return new ClassInfo("SolomonLayout", 1, 1612, 500, reinterpret_cast<CreateInstanceFunction>(&SolomonLayout::createInstance), reinterpret_cast<PersistCallbackFunction>(&SolomonLayout::serializeFieldsCallback), nullptr, 1, parents);
}

void *SolomonLayout::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SolomonLayout", kInstanceKindHeap);
}

void SolomonLayout::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SolomonLayout *SolomonLayout::createInstance() {
	return new SolomonLayout(0);
}

void SolomonLayout::serializeFieldsCallback(SolomonLayout *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SolomonLayout::serializeFields(Persist *persist, int version) {
	if (Gk3Engine::isDeveloperMode()) {
		ClassInfo *layoutClass = ClassInfo::findByName("SolomonLayout");
		ClassInfo *textControlClass = ClassInfo::findByName("TextControl");
		ClassInfo *textBoxClass = ClassInfo::findByName("TextBox");
		ClassInfo *sidneyControlClass = ClassInfo::findByName("SidneyControl");

		persist->comment("member: type=%s, owner type=%s", "TextControl", "SolomonLayout");
		persist->comment("member: type=%s, owner type=%s", "TextControl", "SolomonLayout");
		persist->comment("member: type=%s, owner type=%s", "TextControl", "SolomonLayout");
		persist->comment("member: type=%s, owner type=%s", "TextBox", "SolomonLayout");
		persist->comment("member: type=%s, owner type=%s", "TextControl", "SolomonLayout");
		persist->comment("member: type=%s, owner type=%s", "TextControl", "SolomonLayout");
		persist->comment("member: type=%s, owner type=%s", "TextBox", "SolomonLayout");
		persist->logMember(this, layoutClass, &_solomonText8, textControlClass);
		persist->logMember(this, layoutClass, &_solomonText9, textControlClass);
		persist->logMember(this, layoutClass, &_row3Body, textBoxClass);
		persist->logMember(this, layoutClass, &_rowFrame1, sidneyControlClass);
		persist->comment("member: type=%s, owner type=%s", "SidneyControl", "SolomonLayout");
		persist->logMember(this, layoutClass, &_rowFrame3, sidneyControlClass);
	}

	persist->persistInstanceReference("mpSidneyFile", (void **)&_sidneyFile, ClassInfo::findByName("ConfigFile"));
}

void SolomonLayout::setSidneyFile(ConfigFile *sidneyFile) {
	_sidneyFile = sidneyFile;
}

void SolomonLayout::setup() {
	if (!_sidneyFile) {
		warning("SolomonLayout::setup(): there is no text file");
		return;
	}

	FontMgr *fontMgr = g_engine->getFontMgr();
	Rect rect(0, 0, 300, 408);

	setRect(&rect);

	rect = Rect(0, 0, 100, 90);
	_rowFrame1.setRect(&rect);

	Point position(100, 48);

	_rowFrame1.moveTo(&position);
	_rowFrame1.setVisible(true);

	rect = Rect(0, 0, 100, 180);
	_rowFrame2.setRect(&rect);
	position = Point(100, _rowFrame1.getRect().top + 89);
	_rowFrame2.moveTo(&position);
	_rowFrame2.setVisible(true);

	rect = Rect(0, 0, 100, 90);
	_rowFrame3.setRect(&rect);
	position = Point(100, _rowFrame2.getRect().top + 179);
	_rowFrame3.moveTo(&position);
	_rowFrame3.setVisible(true);

	_solomonText1.setFont(fontMgr->getFont("sid_text_14"));
	_solomonText1.setText(_sidneyFile->getString("SolomonFile1", "").c_str());

	Point size;

	_solomonText1.getRect().getSize(&size);
	position = Point((300 - size.x) / 2, 15);
	_solomonText1.moveTo(&position);
	_solomonText1.setVisible(true);

	_solomonText2.setFont(fontMgr->getFont("sid_text_14"));
	_solomonText2.setText(_sidneyFile->getString("SolomonFile2", "").c_str());
	_solomonText3.setFont(fontMgr->getFont("sid_text_14"));
	_solomonText3.setText(_sidneyFile->getString("SolomonFile3", "").c_str());

	rect = Rect(0, 0, 98, SidneyMgr::kAreaHeight);
	_row1Body.setup(_sidneyFile->getString("SolomonFile4", "").c_str(), &rect, fontMgr->getFont("sid_text_14"));

	Point bodyOrigin(_row1Body.getRect().left, _row1Body.getRect().top);
	Point bodySize(98, _row1Body._yOffset);
	Rect bodyRect(&bodyOrigin, &bodySize);

	_row1Body.setRect(&bodyRect);

	int32 text3Height = _solomonText3.getRect().bottom - _solomonText3.getRect().top;
	int32 text2Width = _solomonText2.getRect().right - _solomonText2.getRect().left;
	int32 text2Height = _solomonText2.getRect().bottom - _solomonText2.getRect().top;
	int32 bodyHeight = _row1Body.getRect().bottom - _row1Body.getRect().top;
	int32 text2Top = (82 - bodyHeight - text3Height - text2Height) / 2 + 48;

	position = Point((100 - text2Width) / 2 + 101, text2Top);
	_solomonText2.moveTo(&position);
	_solomonText2.setVisible(true);

	text2Height = _solomonText2.getRect().bottom - _solomonText2.getRect().top;

	int32 text3Top = text2Top + text2Height + 4;

	position = Point((100 - (_solomonText3.getRect().right - _solomonText3.getRect().left)) / 2 + 100, text3Top);
	_solomonText3.moveTo(&position);
	_solomonText3.setVisible(true);

	text3Height = _solomonText3.getRect().bottom - _solomonText3.getRect().top;
	position = Point(101, text3Top + text3Height + 4);
	_row1Body.moveTo(&position);
	_row1Body.setVisible(true);

	_solomonText5.setFont(fontMgr->getFont("sid_text_14"));
	_solomonText5.setText(_sidneyFile->getString("SolomonFile5", "").c_str());
	_solomonText6.setFont(fontMgr->getFont("sid_text_14"));
	_solomonText6.setText(_sidneyFile->getString("SolomonFile6", "").c_str());

	rect = Rect(0, 0, 98, SidneyMgr::kAreaHeight);
	_row2Body.setup(_sidneyFile->getString("SolomonFile7", "").c_str(), &rect, fontMgr->getFont("sid_text_14"));
	size = Point(98, _row2Body._yOffset);
	_row2Body.setSize(&size);

	int32 text6Height = _solomonText6.getRect().bottom - _solomonText6.getRect().top;
	int32 text5Width = _solomonText5.getRect().right - _solomonText5.getRect().left;
	int32 text5Height = _solomonText5.getRect().bottom - _solomonText5.getRect().top;

	bodyHeight = _row2Body.getRect().bottom - _row2Body.getRect().top;

	int32 text5Top = (172 - bodyHeight - text6Height - text5Height) / 2 + 138;

	position = Point((100 - text5Width) / 2 + 101, text5Top);
	_solomonText5.moveTo(&position);
	_solomonText5.setVisible(true);

	text5Height = _solomonText5.getRect().bottom - _solomonText5.getRect().top;

	int32 text6Top = text5Top + 4 + text5Height;

	position = Point((100 - (_solomonText6.getRect().right - _solomonText6.getRect().left)) / 2 + 100, text6Top);
	_solomonText6.moveTo(&position);
	_solomonText6.setVisible(true);

	text6Height = _solomonText6.getRect().bottom - _solomonText6.getRect().top;
	position = Point(101, text6Top + text6Height + 4);
	_row2Body.moveTo(&position);
	_row2Body.setVisible(true);

	_solomonText8.setFont(fontMgr->getFont("sid_text_14"));
	_solomonText8.setText(_sidneyFile->getString("SolomonFile8", "").c_str());
	_solomonText9.setFont(fontMgr->getFont("sid_text_14"));
	_solomonText9.setText(_sidneyFile->getString("SolomonFile9", "").c_str());

	rect = Rect(0, 0, 98, SidneyMgr::kAreaHeight);
	_row3Body.setup(_sidneyFile->getString("SolomonFile10", "").c_str(), &rect, fontMgr->getFont("sid_text_14"));
	size = Point(98, _row3Body._yOffset);
	_row3Body.setSize(&size);

	int32 text9Height = _solomonText9.getRect().bottom - _solomonText9.getRect().top;
	int32 text8Width = _solomonText8.getRect().right - _solomonText8.getRect().left;
	int32 text8Height = _solomonText8.getRect().bottom - _solomonText8.getRect().top;

	bodyHeight = _row3Body.getRect().bottom - _row3Body.getRect().top;

	int32 text8Top = (82 - bodyHeight - text9Height - text8Height) / 2 + 318;

	position = Point((100 - text8Width) / 2 + 101, text8Top);
	_solomonText8.moveTo(&position);
	_solomonText8.setVisible(true);

	text8Height = _solomonText8.getRect().bottom - _solomonText8.getRect().top;

	int32 text9Top = text8Top + text8Height + 4;

	position = Point((100 - (_solomonText9.getRect().right - _solomonText9.getRect().left)) / 2 + 100, text9Top);
	_solomonText9.moveTo(&position);
	_solomonText9.setVisible(true);

	text9Height = _solomonText9.getRect().bottom - _solomonText9.getRect().top;
	position = Point(101, text9Top + text9Height + 4);
	_row3Body.moveTo(&position);
	_row3Body.setVisible(true);
}

} // End of namespace Gk3
