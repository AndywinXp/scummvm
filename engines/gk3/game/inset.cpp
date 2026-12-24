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

#include "common/stablemap.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/game/action_data.h"
#include "gk3/game/inset.h"
#include "gk3/game/noun.h"
#include "gk3/interface/app.h"
#include "gk3/interface/control.h"
#include "gk3/interface/cursors.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/plates.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"
#include "gk3/resources/file_mgrs.h"
#include "gk3/resources/streams.h"

namespace Gk3 {

static const int32 kInsetLineBufferSize = 512;

InsetData::InsetData(const char *name, NounList *nouns, ActionData *actions) : _type(0), _nouns(nouns), _actions(actions) {
	ClassInfo::registerObject("InsetData", this);

	Common::String fileName = Common::String(name) + ".ins";

	load(fileName.c_str());
}

InsetData::InsetData(int dynamicCtor) : _type(0), _nouns(nullptr), _actions(nullptr) {
	ClassInfo::registerObject("InsetData", this);
}

InsetData::~InsetData() {
	ClassInfo::unregisterObject("InsetData", this);
}

void *InsetData::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "InsetData", kInstanceKindHeap);
}

void InsetData::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *InsetData::initClassInfo() {
	return new ClassInfo("InsetData", 1, 124, 500, reinterpret_cast<CreateInstanceFunction>(&InsetData::createInstance), reinterpret_cast<PersistCallbackFunction>(&InsetData::serializeFieldsCallback), nullptr, 0, nullptr);
}

InsetData *InsetData::createInstance() {
	return new InsetData(0);
}

void InsetData::serializeFieldsCallback(InsetData *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void InsetData::serializeFields(Persist *persist, int version) {
	const int defaultInsetType = 0;

	Persist::persistString(persist, "mName", &_name);
	persist->persistInsetType("mType", &_type, &defaultInsetType);
	persist->persistDeque("mCyclers", &_cyclers, 1);
	persist->persistDeque("mHotSpots", &_hotSpots, 1);
	persist->persistInstanceReference("mpNouns", (void **)&_nouns, ClassInfo::findByName("NounList"));
	persist->persistInstanceReference("mpActions", (void **)&_actions, ClassInfo::findByName("ActionData"));
}

bool InsetData::load(const char *fileName) {
	FileMgr *fileMgr = g_engine->getFileMgr();
	int handleStorage = 0;
	int fileHandle = *fileMgr->open(&handleStorage, fileName, 1);
	if (!fileHandle) {
		if (Gk3Engine::isDeveloperMode())
			warning("Attempted to load an invalid INS file: %s", fileName);

		return false;
	}

	g_engine->setLineSource(fileName, 0);

	Common::StableMap<int32, Common::String> lines;
	GFileStream stream(fileHandle);
	char line[kInsetLineBufferSize];
	int32 lineNumber = 0;
	while (Gk3Engine::readConfigLine(&stream, line, kInsetLineBufferSize, &lineNumber)) {
		if (!Gk3Engine::isBlankLine(line) && !Gk3Engine::isCommentLine(line))
			lines[lineNumber] = line;
	}

	fileMgr->close(fileHandle);

	bool failed = false;
	int section = 0;

	for (Common::StableMap<int32, Common::String>::iterator it = lines.begin(); it != lines.end(); ++it) {
		g_engine->setLineNumber(it->first);
		Common::strlcpy(line, it->second.c_str(), kInsetLineBufferSize);

		if (Gk3Engine::isSectionLine(line)) {
			Common::String header = line + 1;
			uint32 close = header.find(']');
			if (close != Common::String::npos)
				header = Common::String(header.c_str(), header.c_str() + close);

			if (Gk3Engine::stringsEqualIgnoreCase(header.c_str(), "GENERAL")) {
				section = 1;
			} else if (Gk3Engine::stringsEqualIgnoreCase(header.c_str(), "SPRITES")) {
				section = 2;
			} else if (Gk3Engine::stringsEqualIgnoreCase(header.c_str(), "HOT_SPOTS")) {
				section = 3;
			} else if (Gk3Engine::isDeveloperMode()) {
				warning("Unknown header [%s], line:%d, file:%s", header.c_str(), it->first, fileName);
			}
		} else if (section == 1) {
			failed = !parseGeneral(line);
		} else if (section == 2) {
			failed = !parseSprites(line);
		} else if (section == 3) {
			failed = !parseHotSpots(line);
		}
	}

	return !failed;
}

bool InsetData::parseGeneral(char *line) {
	bool failed = false;
	int32 count = 0;
	char *token = g_engine->nextCommaToken(line);
	while (token) {
		if (count >= Gk3Engine::kLineTokenCount) {
			if (Gk3Engine::isDeveloperMode())
				warning("Too many tokens! line:%d,file%s", g_engine->getLineNumber(), g_engine->getLineFileName());

			return false;
		}

		Common::strlcpy(g_engine->getLineToken(count), token, Gk3Engine::kLineTokenSize);
		count++;
		token = g_engine->nextCommaToken(nullptr);
	}

	char text[Gk3Engine::kLineTokenSize];

	if (!g_engine->parseFirstToken(g_engine->getLineToken(0), text)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Unable to read label in [GENERAL],line:%d,file:%s", g_engine->getLineNumber(), g_engine->getLineFileName());

		return false;
	}

	if (!scumm_stricmp(text, "inset")) {
		bool read = g_engine->parseNextToken(text);

		failed = !read;

		if (read)
			_name = text;
	} else if (!scumm_strnicmp(text, "custom", 7)) {
		bool read = g_engine->parseNextToken(text);

		failed = !read;

		if (read) {
			if (Gk3Engine::isDeveloperMode())
				warning("Unknown custom scene type:%s", text);

			failed = true;
			_type = 0;
		}
	} else {
		return !failed;
	}

	if (failed) {
		if (Gk3Engine::isDeveloperMode())
			warning("Error reading %s,line:%d,file:%s", text, g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	return !failed;
}

bool InsetData::parseSprites(char *line) {
	bool failed = true;
	int32 count = 0;
	char *token = g_engine->nextCommaToken(line);
	while (token) {
		if (count >= Gk3Engine::kLineTokenCount) {
			warning("InsetData::parseSprites(): too many tokens, line:%d,file:%s", g_engine->getLineNumber(), g_engine->getLineFileName());
			break;
		}

		Common::strlcpy(g_engine->getLineToken(count), token, Gk3Engine::kLineTokenSize);
		count++;
		token = g_engine->nextCommaToken(nullptr);
	}

	PlateSpec spec;
	char text[Gk3Engine::kLineTokenSize];

	for (int32 index = 0; index < count; index++) {
		bool stop = false;

		if (!g_engine->parseFirstToken(g_engine->getLineToken(index), text)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("Error reading sprite,line:%d,file:%s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (!scumm_stricmp(text, "sprite")) {
			bool read = g_engine->parseNextToken(text);

			failed = !read;

			if (!read)
				stop = true;
			else
				spec.name = text;
		} else if (!scumm_stricmp(text, "noun")) {
			bool read = g_engine->parseNextToken(text);

			failed = !read;

			if (!read) {
				stop = true;
			} else {
				int noun = Gk3Engine::parseNoun(text);
				if (!noun) {
					failed = true;

					if (Gk3Engine::isDeveloperMode())
						warning("Unknown noun %s,line:%d,file:%s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

					stop = true;
				} else {
					spec.noun = noun;
				}
			}
		} else if (!scumm_stricmp(text, "verb")) {
			bool read = g_engine->parseNextToken(text);

			failed = !read;

			if (!read) {
				stop = true;
			} else {
				int verb = 0;

				Gk3Engine::stringToVerb(text, &verb);

				if (!verb) {
					failed = true;

					if (Gk3Engine::isDeveloperMode())
						warning("Unknown verb %s,line:%d,file:%s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

					stop = true;
				} else {
					spec.verb = verb;
				}
			}
		} else if (!scumm_stricmp(text, "pos")) {
			failed = !g_engine->parseInt2(&spec.pos.x);
			stop = failed;
		} else if (!scumm_stricmp(text, "hidden")) {
			failed = false;
			spec.hidden = true;
		} else if (!scumm_stricmp(text, "loop")) {
			failed = false;
			spec.startAnim = true;
		} else if (!scumm_stricmp(text, "series")) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("Series animation sequences not implemented yet.");

			stop = true;
		} else if (!scumm_stricmp(text, "strip")) {
			int32 values[2];

			spec.type = 1;

			bool read = g_engine->parseInt2(values);

			failed = !read;

			if (read) {
				spec.frameCount = values[0];
				spec.frameRate = values[1];
			} else {
				stop = true;
			}
		} else if (!scumm_stricmp(text, "cycle")) {
			bool read = g_engine->parseNextToken(text);

			failed = !read;

			if (!read) {
				stop = true;
			} else if (scumm_stricmp(text, "forward") && scumm_stricmp(text, "backward") && scumm_stricmp(text, "pingpong")) {
				failed = true;

				if (Gk3Engine::isDeveloperMode())
					warning("Unknown cycle type %s,line:%d,file:%s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

				stop = true;
			}
		} else {
			stop = failed;
		}

		if (stop) {
			if (Gk3Engine::isDeveloperMode())
				warning("Error reading %s,line:%d,file:%s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

			break;
		}
	}

	if (spec.name.empty()) {
		failed = true;

		if (Gk3Engine::isDeveloperMode())
			warning("No sprite specified,line:%d,file:%s", g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	if (spec.startAnim && !spec.type && Gk3Engine::isDeveloperMode())
		warning("No sequence specified to loop,line:%d,file:%s", g_engine->getLineNumber(), g_engine->getLineFileName());

	if (failed)
		return false;

	if (!_cyclers.appendReportingDuplicate(spec, true) && Gk3Engine::isDeveloperMode())
		warning("Duplicate sprite entry %s,line:%d,file:%s", spec.name.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

	if (spec.noun)
		_nouns->addNoun(spec.noun, spec.name.c_str(), spec.verb);

	return true;
}

bool InsetData::parseHotSpots(char *line) {
	bool failed = true;
	int32 count = 0;
	char *token = g_engine->nextCommaToken(line);
	while (token) {
		if (count >= Gk3Engine::kLineTokenCount) {
			warning("InsetData::parseHotSpots(): too many tokens, line:%d,file:%s", g_engine->getLineNumber(), g_engine->getLineFileName());
			break;
		}

		Common::strlcpy(g_engine->getLineToken(count), token, Gk3Engine::kLineTokenSize);
		count++;
		token = g_engine->nextCommaToken(nullptr);
	}

	HotSpotSpec spec;
	char text[Gk3Engine::kLineTokenSize];
	bool rectRead = false;

	spec.disabled = false;
	spec.rect = Control::defaultHotSpotRect;
	spec.type = 3;

	for (int32 index = 0; index < count; index++) {
		bool stop = false;

		if (!g_engine->parseFirstToken(g_engine->getLineToken(index), text)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("Error reading hot spot,line:%d,file:%s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		if (!scumm_stricmp(text, "name")) {
			bool read = g_engine->parseNextToken(text);

			failed = !read;

			if (!read)
				stop = true;
			else
				spec.name = text;
		} else if (!scumm_stricmp(text, "noun")) {
			bool read = g_engine->parseNextToken(text);

			failed = !read;

			if (!read) {
				stop = true;
			} else {
				int noun = Gk3Engine::parseNoun(text);
				if (!noun) {
					failed = true;

					if (Gk3Engine::isDeveloperMode())
						warning("Unknown noun %s,line:%d,file:%s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

					stop = true;
				} else {
					spec.noun = noun;
				}
			}
		} else if (!scumm_stricmp(text, "verb")) {
			bool read = g_engine->parseNextToken(text);

			failed = !read;

			if (!read) {
				stop = true;
			} else {
				int verb = 0;

				Gk3Engine::stringToVerb(text, &verb);

				if (!verb) {
					failed = true;

					if (Gk3Engine::isDeveloperMode())
						warning("Unknown verb %s,line:%d,file:%s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

					stop = true;
				} else {
					spec.verb = verb;
				}
			}
		} else {
			if (!scumm_stricmp(text, "rect")) {
				rectRead = g_engine->parseRect(&spec.rect);
				failed = !rectRead;
			} else if (!scumm_stricmp(text, "disabled")) {
				failed = false;
				spec.disabled = true;
			}

			stop = failed;
		}

		if (stop) {
			if (Gk3Engine::isDeveloperMode())
				warning("Error reading %s,line:%d,file:%s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

			break;
		}
	}

	if (!spec.noun) {
		failed = true;

		if (Gk3Engine::isDeveloperMode())
			warning("No noun specified for hotspot,line:%d,file:%s", g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	if (!rectRead) {
		failed = true;

		if (Gk3Engine::isDeveloperMode())
			warning("No rect specified for hotspot,line:%d,file:%s", g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	if (failed)
		return false;

	if (!_hotSpots.appendReportingDuplicate(spec, true) && Gk3Engine::isDeveloperMode())
		warning("Duplicate hotspot entry %s,line:%d,file:%s", spec.name.c_str(), g_engine->getLineNumber(), g_engine->getLineFileName());

	_nouns->addNoun(spec.noun, spec.name.c_str(), spec.verb);
	return true;
}

Inset::Inset(InsetData *data) : ParentControl(g_engine->getScreenRectCopy4()), _background(nullptr), _data(data) {
	ClassInfo::registerObject("Inset", this);

	WaitCursor waitCursor;

	g_engine->setCurrentInset(this);
	g_engine->getInsetLayer()->setCenter(this);
}

Inset::Inset(int dynamicCtor) : ParentControl(dynamicCtor), _background(nullptr), _data(nullptr) {
	ClassInfo::registerObject("Inset", this);
}

Inset::~Inset() {
	ClassInfo::unregisterObject("Inset", this);

	g_engine->getInsetLayer()->setCenter(nullptr);
	g_engine->setCurrentInset(nullptr);
}

void *Inset::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "Inset", kInstanceKindHeap);
}

void Inset::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *Inset::initClassInfo() {
	static const char *const parents[] = {"ParentControl"};

	return new ClassInfo("Inset", 1, 256, 200, reinterpret_cast<CreateInstanceFunction>(&Inset::createInstance), reinterpret_cast<PersistCallbackFunction>(&Inset::serializeFieldsCallback), reinterpret_cast<PersistStaticsFunction>(&Inset::serializeStatics), 1, parents);
}

Inset *Inset::createInstance() {
	return new Inset(0);
}

void Inset::serializeFieldsCallback(Inset *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Inset::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mpData", (void **)&_data, ClassInfo::findByName("InsetData"));
	persist->persistInstanceReference("mpBackground", (void **)&_background, ClassInfo::findByName("SpriteControl"));
	persist->persistPointerDeque("mPlates", &_plates, false, "Plate");
}

void Inset::serializeStatics(Persist *persist) {
	Inset *inset = g_engine->getCurrentInset();

	persist->persistInstanceReference("mpCurrentInset", (void **)&inset, ClassInfo::findByName("Inset"));
	g_engine->setCurrentInset(inset);
}

void Inset::draw(int surface, const RectList *clip) {
	ParentControl::draw(surface, clip);
}

void Inset::open() {
	preOpen();
	createPlates();
	createBackground();
	setVisible(true);
	postOpen();
}

void Inset::close() {
	preClose();
	destroyBackground();
	destroyPlates();
	postClose();
}

void Inset::preOpen() {
}

void Inset::postOpen() {
}

void Inset::preClose() {
}

void Inset::postClose() {
}

void Inset::createPlates() {
	const StdDeque<PlateSpec> &cyclers = _data->getCyclers();
	for (uint32 i = 0; i < cyclers.size(); i++) {
		Plate *plate = new Plate(cyclers[i]);

		_plates.push_back(plate);
		addChildLast(plate, true);
	}

	const StdDeque<HotSpotSpec> &hotSpots = _data->getHotSpots();
	for (uint32 i = 0; i < hotSpots.size(); i++) {
		Plate *plate = new Plate(hotSpots[i]);

		_plates.push_back(plate);
		addChildLast(plate, true);
	}
}

void Inset::createBackground() {
	Point position(g_engine->getScreenRectCopy4()->left, g_engine->getScreenRectCopy4()->top);

	_background = new SpriteControl(&position, g_engine->getSprite(_data->getName().c_str(), 0, 0));
	addChildLast(_background, true);
	_background->setVisible(true);
}

void Inset::destroyBackground() {
	removeChild(_background);
	delete _background;
	_background = nullptr;
}

void Inset::destroyPlates() {
	for (uint32 i = 0; i < _plates.size(); i++) {
		removeChild(_plates[i]);
		delete _plates[i];
	}

	_plates.clear();
}

Plate *Inset::findPlateByName(const char *name) {
	Plate *result = nullptr;

	for (uint32 i = 0; i < _plates.size(); i++) {
		if (Gk3Engine::stringsEqualIgnoreCase(_plates[i]->getName().c_str(), name))
			result = _plates[i];
	}

	return result;
}

Inset *Inset::getCurrentInset() {
	return g_engine->getCurrentInset();
}

} // End of namespace Gk3
