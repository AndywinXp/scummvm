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
#include "gk3/anim/strip_sequence.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/noun_list.h"
#include "gk3/game/noun_object.h"
#include "gk3/game/verb_chooser.h"
#include "gk3/game/verb_table.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursor_mgr.h"
#include "gk3/interface/hot_spot_spec.h"
#include "gk3/interface/plate.h"
#include "gk3/interface/plate_spec.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/resources/file_mgr.h"

namespace Gk3 {

PlateSpec::PlateSpec() : SpecBase(), hidden(false), pos(Point::kInvalidCoordinate, Point::kInvalidCoordinate), cycleType(0), frameCount(1), frameRate(15), startAnim(false) {
}

PlateSpec::PlateSpec(const PlateSpec &other) : SpecBase(other), hidden(other.hidden), pos(other.pos), cycleType(other.cycleType), frameCount(other.frameCount), frameRate(other.frameRate), startAnim(other.startAnim) {
}

PlateSpec &PlateSpec::operator=(const PlateSpec &other) {
	name = other.name;
	alpha = other.alpha;
	noun = other.noun;
	verb = other.verb;
	type = other.type;
	hidden = other.hidden;
	pos = other.pos;
	cycleType = other.cycleType;
	frameCount = other.frameCount;
	frameRate = other.frameRate;
	startAnim = other.startAnim;
	return *this;
}

bool PlateSpec::operator==(const PlateSpec &other) const {
	return nameEquals(&other);
}

Common::String PlateSpec::toString() const {
	return SpecBase::toString("CyclerSpec");
}

bool PlateSpec::persist(Persist *persist, const char *label) {
	persist->beginObject(label);

	bool result = SpecBase::persistFields(persist);

	if (!persistFields(persist))
		result = false;

	persist->endObject();
	return result;
}

bool PlateSpec::persistFields(Persist *persist) {
	const bool defaultFalse = false;
	const int defaultCycleMode = 0;
	const int32 defaultZero = 0;

	bool result = Persist::persistBool(persist, "hidden", &hidden, &defaultFalse);

	if (!Persist::persistPointWithDefault(persist, "pos", &pos.x))
		result = false;

	if (!persist->persistCycleModeText("cycleType", &cycleType, &defaultCycleMode))
		result = false;

	if (!Persist::persistValue(persist, "frameCount", &frameCount, &defaultZero))
		result = false;

	if (!Persist::persistValue(persist, "frameRate", &frameRate, &defaultZero))
		result = false;

	if (!Persist::persistBool(persist, "startAnim", &startAnim, &defaultFalse))
		return false;

	return result;
}

Plate::Plate(const PlateSpec &spec) : CyclerControl(), _noun(0), _defVerb(0), _type(0) {
	ClassInfo::registerObject("Plate", this);

	int alphaBitmap = 0;

	if (!spec.alpha.empty()) {
		Common::String alphaFile = spec.alpha + ".bmp";
		if (g_engine->getFileMgr()->fileExists(alphaFile.c_str()))
			alphaBitmap = g_engine->getBitmap8(spec.alpha.c_str(), 0);
	}

	if (spec.type == 0) {
		StripSequence strip(spec.name.c_str(), 1, 1);

		if (alphaBitmap) {
			strip.getBlitFx()->function = 1;
			strip.getBlitFx()->alphaChannel = alphaBitmap;
		}

		setup(&spec.pos, &strip, 0);
	} else if (spec.type == 1) {
		StripSequence strip(spec.name.c_str(), spec.frameCount, spec.frameRate);

		if (alphaBitmap) {
			strip.getBlitFx()->function = 1;
			strip.getBlitFx()->alphaChannel = alphaBitmap;
		}

		setup(&spec.pos, &strip, spec.cycleType);
	}

	if (!spec.hidden)
		setVisible(true);

	if (spec.startAnim && spec.type)
		loop();

	setFromSpec(&spec);
}

Plate::Plate(const HotSpotSpec &spec) : CyclerControl(), _noun(0), _defVerb(0), _type(0) {
	ClassInfo::registerObject("Plate", this);

	setRect(&spec.rect);

	if (!spec.disabled)
		setVisible(true);

	setFromSpec(&spec);
}

Plate::Plate(int dynamicCtor) : CyclerControl(dynamicCtor), _noun(0), _defVerb(0), _type(0) {
	ClassInfo::registerObject("Plate", this);
}

Plate::~Plate() {
	ClassInfo::unregisterObject("Plate", this);
}

ClassInfo *Plate::initClassInfo() {
	static const char *const parents[] = {"CyclerControl"};

	return new ClassInfo("Plate", 3, 100, 500, reinterpret_cast<CreateInstanceFunction>(&Plate::createInstance), reinterpret_cast<PersistCallbackFunction>(&Plate::serializeFieldsCallback), nullptr, 1, parents);
}

void *Plate::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "Plate", kInstanceKindHeap);
}

Plate *Plate::createInstance() {
	return new Plate(0);
}

void Plate::serializeFieldsCallback(Plate *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Plate::serializeFields(Persist *persist, int version) {
	const int defaultNounNone = 0;
	const int defaultVerbNone = 0;
	const int defaultSpecType = 0;

	Persist::persistString(persist, "mName", &_name);
	persist->persistNounText("mNoun", &_noun, &defaultNounNone);
	persist->persistVerbText("mDefVerb", &_defVerb, &defaultVerbNone);
	persist->persistSpecType("mType", &_type, &defaultSpecType);
}

bool Plate::isPixelOpaque(const Point *point) {
	if (_type == 3)
		return containsPoint(point);

	return CyclerControl::isPixelOpaque(point);
}

int Plate::onLeftClick(const Point *point, int buttons) {
	if (!isPixelOpaque(point) || !_noun)
		return 0;

	ActionMgr *actionMgr = g_engine->getApp()->getActionMgr();
	NounObject *noun = actionMgr->getTopNounList()->findNounById(_noun);
	if (!noun) {
		warning("Plate::onLeftClick(): the noun %d is not in the top noun list", _noun);
		return 1;
	}

	int verb = noun->getDefaultVerb();
	if (verb)
		actionMgr->playAction(_noun, verb, noun, 1, 0);
	else if (noun->hasActiveAction())
		VerbChooser::create(noun, point, false);

	return 1;
}

int Plate::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	CursorMgr *cursorMgr = g_engine->getApp()->getCursorMgr();
	CursorSpec *spec = nullptr;

	if (isPixelOpaque(point) && _noun) {
		NounList *nouns = g_engine->getApp()->getActionMgr()->getTopNounList();
		if (nouns) {
			NounObject *noun = nouns->findNounById(_noun);
			if (noun) {
				int verb = noun->getDefaultVerb();
				if (verb) {
					spec = cursorMgr->getSpec(VerbTable::getCursor(verb), 0);
				} else if (noun->hasMyScript()) {
					spec = cursorMgr->getSpec("c_zoom", 0);
				}
			}
		}
	}

	if (!spec)
		spec = cursorMgr->getSpec(nullptr, 1);

	setCursor(spec);
	return 0;
}

void Plate::setFromSpec(const SpecBase *spec) {
	_name = spec->name;
	_noun = spec->noun;
	_defVerb = spec->verb;
	_type = spec->type;
}

} // End of namespace Gk3
