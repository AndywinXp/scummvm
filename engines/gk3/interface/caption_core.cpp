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
#include "gk3/base/geometry_types.h"
#include "gk3/base/timers.h"
#include "gk3/config/config.h"
#include "gk3/game/game_state.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/text_controls.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_db.h"
#include "gk3/sound/sound.h"

namespace Gk3 {

static const char *const kBreakChars = " \t-/";
static const char *const kDefaultFontName = "f_cherryred";

static const int kDebugFlagHideCaptions = 6;
static const int kSoundInitAttemptLimit = 25;

static const char *const kColorNames[CaptionMgr::kFontColorCount] = {
	"almond", "antiquewhite", "arctic", "blueberry", "bondiblue", "burgandy", "camel", "cherryred", "coral", "cornflower", "dustypink",
	"ebony", "emeraldgreen", "espresso", "ginger", "grape", "graphite", "greyheather", "huntergreen", "ice", "indigo", "ivory", "jadegreen",
	"kahki", "lavender", "lightblue", "lightgreen", "lime", "maize", "navyblue", "periwinkle", "powder", "purple", "putty", "regalblue",
	"rose", "rye", "salmon", "slate", "spearmint", "strawberry", "sunyellow", "tangerine", "thistle"
};

static const char *const kFontMemberNames[CaptionMgr::kFontColorCount] = {
	"malmond", "mantiquewhite", "marctic", "mblueberry", "mbondiblue", "mburgandy", "mcamel", "mcherryred", "mcoral", "mcornflower", "mdustypink",
	"mebony", "memeraldgreen", "mespresso", "mginger", "mgrape", "mgraphite", "mgreyheather", "mhuntergreen", "mice", "mindigo", "mivory", "mjadegreen",
	"mkahki", "mlavender", "mlightblue", "mlightgreen", "mlime", "mmaize", "mnavyblue", "mperiwinkle", "mpowder", "mpurple", "mputty", "mregalblue",
	"mrose", "mrye", "msalmon", "mslate", "mspearmint", "mstrawberry", "msunyellow", "mtangerine", "mthistle"
};

Caption::Caption(const Point *lowerLeft, int width, const char *text, Font *font) : Control(), GNotifyTarget(), _handle(0), _font(font), _numLines(0), _yOffset(0), _width(width), _lowerLeft(*lowerLeft), _timer(nullptr) {
	ClassInfo::registerObject("Caption", this);

	memset(_breakOffsets, 0, sizeof(_breakOffsets));
	memset(_xOffsets, 0, sizeof(_xOffsets));
	_handle = g_engine->getCaptionNextHandle()++;
	_text = text;

	if (!_font)
		_font = g_engine->getFontMgr()->getFont(kDefaultFontName);

	layoutText();
}

Caption::Caption(int dynamicCtor) : Control(dynamicCtor), GNotifyTarget(dynamicCtor), _handle(0), _font(nullptr), _numLines(0), _yOffset(0), _width(0), _lowerLeft(0, 0), _timer(nullptr) {
	ClassInfo::registerObject("Caption", this);

	memset(_breakOffsets, 0, sizeof(_breakOffsets));
	memset(_xOffsets, 0, sizeof(_xOffsets));
}

Caption::~Caption() {
	ClassInfo::unregisterObject("Caption", this);

	if (_timer)
		_timer->destroy();
}

ClassInfo *Caption::initClassInfo() {
	static const char *const parents[] = {"Control", "GNotifyTarget"};

	return new ClassInfo("Caption", 3, 264, 500, reinterpret_cast<CreateInstanceFunction>(&Caption::createInstance), reinterpret_cast<PersistCallbackFunction>(&Caption::serializeFieldsCallback), reinterpret_cast<PersistStaticsFunction>(&Caption::serializeStatics), 2, parents);
}

void *Caption::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "Caption", kInstanceKindHeap);
}

void Caption::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

Caption *Caption::createInstance() {
	return new Caption(0);
}

void Caption::serializeFieldsCallback(Caption *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Caption::serializeStatics(Persist *persist) {
	const uint32 defaultZeroUnsigned = 0;

	Persist::persistValue(persist, "mNextHandle", &g_engine->getCaptionNextHandle(), &defaultZeroUnsigned);
}

void Caption::serializeFields(Persist *persist, int version) {
	const uint32 defaultZeroUnsigned = 0;
	const int32 defaultZeroInt = 0;
	const int32 defaultOrigin[2] = { 0, 0 };

	Persist::persistValue(persist, "mHandle", &_handle, &defaultZeroUnsigned);
	Persist::persistString(persist, "mText", &_text);
	Gk3Engine::persistFont(persist, "mFont", &_font);
	Persist::persistValue(persist, "mNumLines", &_numLines, &defaultZeroInt);
	persist->serializeIntVectorRange("mBreakOffsets", _breakOffsets, _xOffsets, 1);
	persist->serializeIntVectorRange("mXOffsets", _xOffsets, &_xOffsets[kMaxLines], 1);
	Persist::persistValue(persist, "mYOffset", &_yOffset, &defaultZeroInt);
	Persist::persistValue(persist, "mWidth", &_width, &defaultZeroInt);
	Persist::persistPointOrBytes(persist, "mLowerLeft", &_lowerLeft.x, defaultOrigin);
	persist->persistInstanceReference("mpTimer", (void **)&_timer, ClassInfo::findByName("Timer"));
}

void Caption::layoutText() {
	int32 widths[kMaxLines];

	memset(widths, 0, sizeof(widths));

	if (!_text.empty()) {
		int32 length = _text.size();

		_numLines = _font->wordWrap(_breakOffsets, widths, kMaxLines, kBreakChars, _width, _text.c_str(), length);
		if (_numLines > kMaxLines) {
			warning("Caption::layoutText(): the text needs %d lines, only %d are kept", _numLines, (int)kMaxLines);
			_numLines = kMaxLines;
		}

		if (_numLines > 1) {
			int32 firstLineCount = _numLines;
			int32 sum = 0;

			for (int32 i = 0; i < _numLines; i++)
				sum += widths[i];

			int32 maxWidth = sum / firstLineCount;
			while (maxWidth < _width) {
				_numLines = _font->wordWrap(_breakOffsets, widths, kMaxLines, kBreakChars, maxWidth, _text.c_str(), length);
				if (_numLines > kMaxLines) {
					warning("Caption::layoutText(): the text needs %d lines, only %d are kept", _numLines, (int)kMaxLines);
					_numLines = kMaxLines;
				}

				if (firstLineCount >= _numLines)
					break;

				int32 widened = maxWidth + _font->getMaxGlyphWidth() + _font->getCharExtra();

				maxWidth = widened < _width ? widened : _width;
			}
		}

		_yOffset = _font->getLineExtra() + _numLines * (_font->getLineHeight() + _font->getLineExtra());

		for (int32 i = 0; i < _numLines; i++)
			_xOffsets[i] = _width / 2 - widths[i] / 2;
	}

	Point position(_lowerLeft.x, _lowerLeft.y - _yOffset);

	setPosition(&position);

	Point size(_width, _yOffset);

	setSize(&size);
}

void Caption::draw(int surface, const RectList *clip) {
	if (!_visible || _text.empty())
		return;

	Rect rect = _rect;
	RectList clipped;
	if (clip->clip(&rect, &clipped)) {
		int32 lineStep = _font->getLineHeight() + _font->getLineExtra();

		for (uint32 i = 0; i < clipped.getCount(); i++) {
			int32 y = rect.top;

			for (int32 line = 0; line < _numLines; line++) {
				int32 start = line ? _breakOffsets[line - 1] : 0;
				int32 length = _breakOffsets[line] - start;
				Point position(_xOffsets[line], y);

				_font->drawString(surface, &position, 4, _text.c_str() + start, length, &clipped.getRect(i), nullptr);
				y += lineStep;
			}
		}
	}

	clipped.clear();
}

void Caption::setLowerLeft(const Point *lowerLeft) {
	_lowerLeft = *lowerLeft;

	Point position(_lowerLeft.x, _lowerLeft.y - _yOffset);

	setPosition(&position);
}

void Caption::startTimer(int duration, int useTime) {
	_timer = new Timer();
	_timer->setUseTime(useTime);
	_timer->setParent(g_engine->getApp()->getLayerMgr()->getCaptionMgr());
	_timer->setPeriod(duration);
	_timer->getNotify()->setTarget(getHandle());
	_timer->getNotify()->setCode(-1);
	_timer->start();
}

void Caption::onNotifyTarget(int code) {
	g_engine->getApp()->getLayerMgr()->getCaptionMgr()->removeCaption(_handle);
}

CaptionMgr::CaptionMgr() : ParentControl(), _background(0, 1.0f), _useBackground(false), _captionsEnabled(false), _cachedSoundOk(false), _config(nullptr) {
	ClassInfo::registerObject("CaptionMgr", this);

	for (int i = 0; i < kFontColorCount; i++)
		_colorFonts[i] = nullptr;

	refreshCaptionsOption(true);
	g_engine->getCaptionNextLowerLeft() = Point(0, g_engine->getScreenHeight());
	setRect(&Rect::zero);

	ConfigFile *staticConfig = g_engine->getApp()->getStaticConfig();

	staticConfig->setSection("Captions");
	_useBackground = staticConfig->getBool("Shaded Captions", false);

	const uint32 defaultColor = 0;
	float darkness = (float)((double)staticConfig->getInt("Shaded Caption Darkness", 50) * 0.0099999998);
	uint32 color = staticConfig->getColor("Shaded Caption Color", defaultColor);

	if (darkness != _background._darkness) {
		_background._darkness = darkness;
		_background.refresh();
	}

	if (_background._color != color) {
		_background._color = color;
		_background.refresh();
	}

	_config = new ConfigFile("fontcolor.txt", nullptr);
	if (!_config->load(true) && Gk3Engine::isDeveloperMode())
		warning("CaptionMgr::CaptionMgr(): unable to find/load/read font color config file 'fontcolor.txt'");

	setVisible(true);
}

CaptionMgr::CaptionMgr(int dynamicCtor) : ParentControl(dynamicCtor), _background(dynamicCtor), _useBackground(false), _captionsEnabled(false), _cachedSoundOk(false), _config(nullptr) {
	ClassInfo::registerObject("CaptionMgr", this);

	for (int i = 0; i < kFontColorCount; i++)
		_colorFonts[i] = nullptr;

	g_engine->getCaptionNextLowerLeft() = Point(0, g_engine->getScreenHeight());
}

CaptionMgr::~CaptionMgr() {
	ClassInfo::unregisterObject("CaptionMgr", this);

	delete _config;
	_captions.clear();
}

ClassInfo *CaptionMgr::initClassInfo() {
	static const char *const parents[] = {"ParentControl"};

	return new ClassInfo("CaptionMgr", 7, 484, 200, reinterpret_cast<CreateInstanceFunction>(&CaptionMgr::createInstance), reinterpret_cast<PersistCallbackFunction>(&CaptionMgr::serializeFieldsCallback), nullptr, 1, parents);
}

void *CaptionMgr::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "CaptionMgr", kInstanceKindHeap);
}

void CaptionMgr::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

CaptionMgr *CaptionMgr::createInstance() {
	return new CaptionMgr(0);
}

void CaptionMgr::serializeFieldsCallback(CaptionMgr *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void CaptionMgr::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;

	for (int i = 0; i < kFontColorCount; i++)
		Gk3Engine::persistFont(persist, kFontMemberNames[i], &_colorFonts[i]);

	persistCaptions(persist, "mCaptions", 1);
	persist->comment("member: type=%s, owner type=%s", "ColorControl", "CaptionMgr");
	Persist::persistBool(persist, "mbUseBackground", &_useBackground, &defaultFalse);
	persist->persistInstanceReference("config", (void **)&_config, ClassInfo::findByName("ConfigFile"));

	if (!persist->isSaving())
		_captionsEnabled = g_engine->getRegistry()->getCaptions();
}

bool CaptionMgr::persistCaptions(Persist *persist, const char *name, int32 kind) {
	PersistScope scope(persist, name, kind);
	int32 count = (int32)_captions.size();
	Common::String countKey = scope.getName() + "-count";
	bool result = Persist::persistInt(persist, countKey.c_str(), &count, &count);

	if (count < 0) {
		warning("CaptionMgr::persistCaptions(): negative count %d", count);
		count = 0;
	}

	_captions.resize(count);

	for (int32 index = 0; index < count; index++) {
		Common::String key = scope.getName() + Gk3Engine::toString(index);
		SRepRttiBase *block = _captions[index].getBlock();
		if (!persist->persistInstanceReference(key.c_str(), (void **)&block, ClassInfo::findByName("SRepRttiBase")))
			result = false;

		_captions[index].setBlock(block);
	}

	return result;
}

Font *CaptionMgr::getOrLoadColorFont(Font *cached, const char *colorName) {
	if (cached)
		return cached;

	Common::String fontName = Common::String("f_") + colorName;
	return g_engine->getFontMgr()->getFont(fontName.c_str());
}

char CaptionMgr::colorNameChar(const char *colorName, int index) {
	for (int i = 0; i < index; i++) {
		if (!colorName[i])
			return 0;
	}

	return colorName[index];
}

Font *CaptionMgr::getFontByColor(const char *colorName) {
	if (Gk3Engine::isDeveloperMode()) {
		bool valid = false;

		for (int i = 0; i < kFontColorCount; i++) {
			if (!strcmp(colorName, kColorNames[i])) {
				valid = true;
				break;
			}
		}

		if (!valid)
			warning("CaptionMgr::getFontByColor(): font %s is not a valid color choice, check spelling (capitalization is not important)", colorName);
	}

	int slot = -1;

	switch (tolower(colorName[0])) {
	case 'a':
		switch (colorNameChar(colorName, 1)) {
		case 'l':
			slot = 0;
			break;
		case 'n':
			slot = 1;
			break;
		case 'r':
			slot = 2;
			break;
		default:
			break;
		}

		break;
	case 'b':
		switch (colorNameChar(colorName, 1)) {
		case 'l':
			slot = 3;
			break;
		case 'o':
			slot = 4;
			break;
		case 'u':
			slot = 5;
			break;
		default:
			break;
		}

		break;
	case 'c':
		slot = 6;
		break;
	case 'd':
		slot = 10;
		break;
	case 'e':
		switch (colorNameChar(colorName, 1)) {
		case 'b':
			slot = 11;
			break;
		case 'm':
			slot = 12;
			break;
		case 's':
			slot = 13;
			break;
		default:
			break;
		}

		break;
	case 'g':
		switch (colorNameChar(colorName, 2)) {
		case 'a':
			if (colorNameChar(colorName, 4) == 'e')
				slot = 15;
			else if (colorNameChar(colorName, 4) == 'h')
				slot = 16;

			break;
		case 'e':
			slot = 17;
			break;
		case 'n':
			slot = 14;
			break;
		default:
			break;
		}

		break;
	case 'h':
		slot = 18;
		break;
	case 'i':
		slot = 19;
		break;
	case 'j':
		slot = 22;
		break;
	case 'k':
		slot = 23;
		break;
	case 'l':
		switch (colorNameChar(colorName, 2)) {
		case 'g':
			if (colorNameChar(colorName, 5) == 'b')
				slot = 25;
			else if (colorNameChar(colorName, 5) == 'g')
				slot = 26;

			break;
		case 'm':
			slot = 27;
			break;
		case 'v':
			slot = 24;
			break;
		default:
			break;
		}

		break;
	case 'm':
		slot = 28;
		break;
	case 'n':
		slot = 29;
		break;
	case 'p':
		switch (colorNameChar(colorName, 3)) {
		case 'd':
			slot = 31;
			break;
		case 'i':
			slot = 30;
			break;
		case 'p':
			slot = 32;
			break;
		case 't':
			slot = 33;
			break;
		default:
			break;
		}

		break;
	case 'r':
		switch (colorNameChar(colorName, 1)) {
		case 'e':
			slot = 34;
			break;
		case 'o':
			slot = 35;
			break;
		case 'y':
			slot = 36;
			break;
		default:
			break;
		}

		break;
	case 's':
		switch (colorNameChar(colorName, 1)) {
		case 'a':
			slot = 37;
			break;
		case 'l':
			slot = 38;
			break;
		case 'p':
			slot = 39;
			break;
		case 't':
			slot = 40;
			break;
		case 'u':
			slot = 41;
			break;
		default:
			break;
		}

		break;
	case 't':
		switch (colorNameChar(colorName, 1)) {
		case 'a':
			slot = 42;
			break;
		case 'h':
			slot = 43;
			break;
		default:
			break;
		}

		break;
	default:
		break;
	}

	if (slot < 0)
		return nullptr;

	return getOrLoadColorFont(_colorFonts[slot], colorName);
}

Common::String CaptionMgr::getFontColorName(const char *speaker) {
	_config->setSection("FONTCOLORS");

	Common::String name = _config->getString(speaker, "");
	if (name.empty()) {
		name = _config->getString("NOTLISTED", "");
		if (name.empty() && Gk3Engine::isDeveloperMode())
			warning("CaptionMgr::getFontColorName(): unable to find/load/read 'NOTLISTED' font color from config file");
	}

	name.toLowercase();
	return name;
}

void CaptionMgr::updateBackground() {
	if (_background.isVisible())
		removeChild(&_background);

	fitToChildren(false);

	if (_useBackground && !_captions.empty()) {
		_background.setRect(&_rect);

		if (!_background.isVisible())
			_background.setVisible(true);

		addChildLast(&_background, true);
	} else if (_background.isVisible()) {
		_background.hide();
	}
}

void CaptionMgr::preloadSpeakerFont(int noun) {
	Common::String speaker = Gk3Engine::nounToString(noun);
	Common::String colorName = getFontColorName(speaker.c_str());

	getFontByColor(colorName.c_str());
}

int CaptionMgr::addCaption(const char *text, int noun) {
	Common::String speaker = Gk3Engine::nounToString(noun);
	Common::String colorName = getFontColorName(speaker.c_str());
	return addCaption(text, colorName.c_str());
}

int CaptionMgr::addCaption(const char *text, const char *colorName) {
	refreshCaptionsOption(false);

	if (!_captionsEnabled || g_engine->getApp()->getGameState()->isStateTwo() || !strlen(text))
		return 0;

	while (_captions.size() >= kMaxCaptions) {
		RefPtr<Caption> oldest = _captions[_captions.size() - 1];

		_captions.pop_back();
		removeChild(oldest.get());
	}

	Point nextLowerLeft = g_engine->getCaptionNextLowerLeft();
	Caption *created = new Caption(&nextLowerLeft, g_engine->getScreenWidth(), text, getFontByColor(colorName));
	Point stackPosition(created->getRect().left, created->getRect().top);

	if (!g_engine->getDebugManagerFlag(kDebugFlagHideCaptions)) {
		addChildFirst(created, true);
		created->setVisible(true);
	}

	for (uint32 i = 0; i < _captions.size(); i++) {
		_captions[i]->setLowerLeft(&stackPosition);
		stackPosition = Point(_captions[i]->getRect().left, _captions[i]->getRect().top);
	}

	RefPtr<Caption> reference(created);

	_captions.insert_at(0, reference);
	updateBackground();
	return created->getCaptionHandle();
}

void CaptionMgr::refreshCaptionsOption(bool force) {
	GSoundMgr *soundMgr = g_engine->getSoundMgr();
	bool soundOk = !soundMgr || soundMgr->getInitAttempts() < kSoundInitAttemptLimit;
	if (force || soundOk != _cachedSoundOk) {
		_captionsEnabled = g_engine->getRegistry()->getCaptions();
		_cachedSoundOk = soundOk;
	}
}

void CaptionMgr::removeCaption(int handle) {
	bool found = false;
	Point stackPosition = g_engine->getCaptionNextLowerLeft();
	uint32 foundIndex = 0;
	RefPtr<Caption> removed;

	for (uint32 i = 0; i < _captions.size(); i++) {
		if ((int)_captions[i]->getCaptionHandle() == handle) {
			foundIndex = i;
			found = true;
			removed = _captions[i];
		} else {
			if (found)
				_captions[i]->setLowerLeft(&stackPosition);

			stackPosition = Point(_captions[i]->getRect().left, _captions[i]->getRect().top);
		}
	}

	if (found) {
		_captions.remove_at(foundIndex);

		if (!g_engine->getDebugManagerFlag(kDebugFlagHideCaptions))
			removeChild(removed.get());

		updateBackground();
	}
}

void CaptionMgr::removeAllCaptions() {
	while (!_captions.empty()) {
		RefPtr<Caption> front = _captions[0];

		_captions.remove_at(0);

		if (!g_engine->getDebugManagerFlag(kDebugFlagHideCaptions))
			removeChild(front.get());
	}

	updateBackground();
}

void CaptionMgr::startCaptionTimer(int handle, int duration, int useTime) {
	for (uint32 i = 0; i < _captions.size(); i++) {
		if ((int)_captions[i]->getCaptionHandle() == handle) {
			_captions[i]->startTimer(duration, useTime);
			return;
		}
	}
}

} // End of namespace Gk3
