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

#include "video/quicktime/modern/tween_core.h"

#include "common/array.h"
#include "common/endian.h"
#include "common/textconsole.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/errors.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

typedef QuickTime::AtomContainer::Atom Atom;

const OSType kTagSequenceEntry = MKTAG('s', 'e', 'q', 'e');
const OSType kTagTween = MKTAG('t', 'w', 'e', 'n');
const OSType kTagTweenType = MKTAG('t', 'w', 'n', 't');
const OSType kTagStart = MKTAG('t', 'w', 's', 't');
const OSType kTagDuration = MKTAG('t', 'w', 'd', 'u');
const OSType kTagData = MKTAG('d', 'a', 't', 'a');
const OSType kTagInterpolation = MKTAG('i', 'n', 't', 'r');
const OSType kTagMaximum = MKTAG('o', 'm', 'a', 'x');
const OSType kTagMinimum = MKTAG('o', 'm', 'i', 'n');

// The error of an atom that has children when its data is asked for
const ComponentResult kAtomHasChildren = -2102;

// The duration that the tweens of a product of matrices have: their time is the percent of the
// whole
const TimeValue kUnitDuration = 0x10000;

// The number in an atom of 4 bytes; false when the atom is not that
bool readNumber(const QuickTime::AtomContainer &container, Atom atom, bool bigEndian, uint32 &value) {
	uint32 size = 0;
	const byte *data = atom ? container.dataOf(atom, size) : nullptr;
	if (!data || size != 4)
		return false;

	value = bigEndian ? READ_BE_UINT32(data) : READ_LE_UINT32(data);
	return true;
}

// A floating point number turned into a whole one the way the CPU does, for the numbers that are
// too large to fit
int64 wholeNumber(double value) {
	if (value != value)
		return 0;

	if (value >= 9223372036854775807.0)
		return 0x7FFFFFFFFFFFFFFFLL;

	if (value <= -9223372036854775808.0)
		return -0x7FFFFFFFFFFFFFFFLL - 1;

	return (int64)value;
}

/**
 * The 'mulm' tween: the product of the matrices that the tweens of its data make, each of them run
 * on the percent as if it were its time.
 */
class MultiMatrixTweener : public Tweener {
public:
	explicit MultiMatrixTweener(Version version) : _version(version) {}

	ComponentResult initialize(const QuickTime::AtomContainer &container, Atom tweenAtom, Atom dataAtom) override {
		_tweens.clear();
		if (!dataAtom)
			return kParamErr;

		const uint count = container.countChildren(dataAtom, kTagTween);
		for (uint i = 1; i <= count; i++) {
			Common::SharedPtr<Tween> tween(new Tween(container, _version));
			const ComponentResult error = tween->init(container.findChild(dataAtom, kTagTween, i), kUnitDuration);
			if (error != kNoErr) {
				_tweens.clear();
				return error;
			}

			_tweens.push_back(tween);
		}

		return kNoErr;
	}

	ComponentResult doTween(Fixed percent, TweenOutput &output) override {
		Matrix matrix;
		matrixIdentity(matrix);

		for (uint i = 0; i < _tweens.size(); i++) {
			TweenOutput result;
			_tweens[i]->doTween(percent, result);

			if (result.size() == sizeof(Matrix::m)) {
				Matrix part;
				memcpy(part.m, result.data(), sizeof(part.m));
				matrixConcat(part, matrix);
			}
		}

		output.set(matrix.m, sizeof(matrix.m));
		return kNoErr;
	}

private:
	Version _version;
	Common::Array<Common::SharedPtr<Tween> > _tweens;
};

} // End of anonymous namespace

Fixed tweenPercent(TimeValue elapsed, TimeValue duration) {
	if (elapsed < 0)
		return 0;

	if (duration > elapsed)
		return (Fixed)((uint32)fixDiv(elapsed, duration) & 0xFFFFFFF0u);

	return 0x10000;
}

Tween::Tween(const QuickTime::AtomContainer &container, Version version) : _container(container), _version(version), _type(0),
		_rootTweenAtom(0), _tweenAtom(0), _dataAtom(0), _sequenceAtom(0), _startTime(0), _duration(0), _sequenceLowerPercent(0),
		_sequenceUpperPercent(0), _timeScale(0), _timeOffset(0), _currentInterpolationId(0) {
}

Tween::~Tween() {
}

ComponentResult Tween::init(Atom tweenAtom, TimeValue maxTime) {
	_rootTweenAtom = tweenAtom;

	// A tween of entries starts with the first one
	Atom parentAtom = tweenAtom;
	Atom dataAtom = 0;
	if (_container.findChild(tweenAtom, kTagSequenceEntry, 1)) {
		_sequenceAtom = tweenAtom;
		const ComponentResult error = findSequenceEntry(0, parentAtom, dataAtom);
		if (error != kNoErr)
			return error;
	} else {
		dataAtom = _container.findChildById(tweenAtom, kTagData, 1);
	}

	const Atom typeAtom = _container.findChildById(parentAtom, kTagTweenType, 1);
	if (!typeAtom)
		return kParamErr;

	uint32 size = 0;
	const byte *data = _container.dataOf(typeAtom, size);
	if (!data)
		return kAtomHasChildren;

	if (size < 4)
		return kParamErr;

	_type = READ_BE_UINT32(data);
	switch (_type) {
	case kTweenList:
		_tweener.reset(createListTweener());
		break;
	case kTweenSpin:
		_tweener.reset(createSpinTweener());
		break;
	case kTweenMultiMatrix:
		_tweener.reset(new MultiMatrixTweener(_version));
		break;
	case kTweenPolygon:
		_tweener.reset(createPolygonTweener(_version));
		break;
	case kTweenRegion:
		_tweener.reset(createRegionTweener());
		break;
	case kTweenPathPoint:
	case kTweenPathMatrixTranslationRotation:
	case kTweenPathMatrixTranslation:
	case kTweenPathMatrixRotation:
	case kTweenPathXToY:
	case kTweenPathYToX:
		_tweener.reset(createPathTweener(_type, _version));
		break;
	default:
		if (_type < kTweenShort || _type > kTweenFixedPoint)
			warning("QuickTime: the tween type %08x is not made", _type);

		break;
	}

	return setCurrentAtoms(parentAtom, dataAtom, maxTime, true);
}

// The entry of the sequence that a percent is in: the entries end at the percent that each holds,
// and the first whose end is not before the percent is the one; a percent past the end of the last
// takes the last
ComponentResult Tween::findSequenceEntry(Fixed percent, Atom &tweenAtom, Atom &dataAtom) {
	_sequenceUpperPercent = 0;
	_sequenceLowerPercent = 0;

	int32 tweenAtomId = 0;
	int32 dataAtomId = 0;
	const uint count = _container.countChildren(_sequenceAtom, kTagSequenceEntry);
	for (uint index = 1; index <= count && !_sequenceUpperPercent; index++) {
		uint32 size = 0;
		const byte *data = _container.dataOf(_container.findChild(_sequenceAtom, kTagSequenceEntry, index), size);

		int32 endPercent = 0;
		if (data && size >= 12) {
			endPercent = (int32)READ_BE_UINT32(data);
			tweenAtomId = (int32)READ_BE_UINT32(data + 4);
			dataAtomId = (int32)READ_BE_UINT32(data + 8);
		}

		if (endPercent < percent)
			_sequenceLowerPercent = endPercent;
		else
			_sequenceUpperPercent = endPercent;
	}

	tweenAtom = _container.findChildById(_sequenceAtom, kTagTween, tweenAtomId);
	if (!tweenAtom)
		return kParamErr;

	dataAtom = _container.findChildById(tweenAtom, kTagData, dataAtomId);
	return dataAtom ? (ComponentResult)kNoErr : (ComponentResult)kParamErr;
}

// Make the atoms that the tween runs on the current ones: what is read from the atom of the tween,
// and the data of the kind of value
ComponentResult Tween::setCurrentAtoms(Atom tweenAtom, Atom dataAtom, TimeValue maxTime, bool initialize) {
	const Atom previousDataAtom = _dataAtom;
	if (dataAtom == previousDataAtom)
		return kNoErr;

	// The interpolation that is looked for is the one named after the data atom that the tween had,
	// the first time the one of the root of the container
	const int32 previousId = _container.idOf(previousDataAtom ? previousDataAtom : QuickTime::AtomContainer::kRoot);
	const bool tweenAtomChanged = _tweenAtom != tweenAtom;
	_tweenAtom = tweenAtom;
	_dataAtom = dataAtom;

	uint32 number = 0;
	if (tweenAtomChanged || initialize) {
		if (readNumber(_container, _container.findChildById(tweenAtom, kTagStart, 1), true, number))
			_startTime = (TimeValue)number;

		if (readNumber(_container, _container.findChildById(tweenAtom, kTagDuration, 1), true, number))
			_duration = (TimeValue)number;
	}

	ComponentResult result = kNoErr;
	if (initialize) {
		if (maxTime)
			_duration = maxTime;

		// A kind of value that cannot read its data makes none
		if (_tweener && _tweener->initialize(_container, tweenAtom, dataAtom) != kNoErr)
			_tweener.reset();
	} else if (_tweener) {
		result = _tweener->initialize(_container, tweenAtom, dataAtom);
		if (result != kNoErr)
			return result;
	}

	if (!tweenAtomChanged && _currentInterpolationId == previousId)
		return result;

	return makeTimeTween(tweenAtom, previousId);
}

// The tween that gives the time of this one, when the tween atom has an 'intr' atom for the id: its
// atom holds the id of a tween inside the root tween. The numbers of the atoms 'intr', 'omax' and
// 'omin' are not swapped: they are what a little endian host reads from the bytes
ComponentResult Tween::makeTimeTween(Atom tweenAtom, int32 id) {
	const Atom interpolation = _container.findChildById(tweenAtom, kTagInterpolation, id);
	if (!interpolation) {
		_timeTween.reset();
		_currentInterpolationId = id;
		return kNoErr;
	}

	uint32 number = 0;
	if (!readNumber(_container, interpolation, false, number))
		return kParamErr;

	const Atom target = _container.findChildById(_rootTweenAtom, kTagTween, (int32)number);
	if (!target)
		return kParamErr;

	_timeOffset = 0;
	_timeScale = 0;
	const Atom maximumAtom = _container.findChild(target, kTagMaximum, 1);
	if (maximumAtom) {
		uint32 maximum = 0;
		if (!readNumber(_container, maximumAtom, false, maximum))
			return kParamErr;

		const Atom minimumAtom = _container.findChild(target, kTagMinimum, 1);
		if (minimumAtom) {
			uint32 minimum = 0;
			if (!readNumber(_container, minimumAtom, false, minimum))
				return kParamErr;

			_timeOffset = (TimeValue)minimum;
		}

		_timeScale = fixDiv(_duration, (int32)((uint32)maximum - (uint32)_timeOffset));
	}

	Common::ScopedPtr<Tween> tween(new Tween(_container, _version));
	const ComponentResult error = tween->init(target, _duration);
	if (error != kNoErr)
		return error;

	_timeTween.reset(tween.release());
	_currentInterpolationId = id;
	return kNoErr;
}

ComponentResult Tween::doTween(TimeValue atTime, TweenOutput &output) {
	output.clear();

	// A tween that is bent in time runs on the time that another tween makes of this one
	TimeValue tweenTime = atTime;
	if (_timeTween) {
		const ComponentResult error = _timeTween->doTween(atTime, _timeResult);
		if (error != kNoErr)
			return error;

		tweenTime = _timeResult.int32Value();
		if (_timeScale)
			tweenTime = (TimeValue)wholeNumber(((double)tweenTime - (double)_timeOffset) * ((double)_timeScale * (1.0 / 65536.0)));
	}

	Atom dataAtom = _dataAtom;
	Fixed percent = tweenPercent(tweenTime - _startTime, _duration);

	if (_sequenceAtom) {
		// The percent leaves the entry that the tween was in: the entry that it is in now is made
		// current
		if (_sequenceLowerPercent >= percent || _sequenceUpperPercent < percent) {
			Atom entryTween = 0;
			Atom entryData = 0;
			if (findSequenceEntry(percent, entryTween, entryData) != kNoErr || setCurrentAtoms(entryTween, entryData, 0, false) != kNoErr)
				return makeValue(dataAtom, percent, output);

			dataAtom = entryData;
		}

		// Inside the entry the percent counts from where it starts to where it ends
		percent = (Fixed)((uint32)fixDiv(percent - _sequenceLowerPercent, _sequenceUpperPercent - _sequenceLowerPercent) & 0xFFFFFFF0u);
	}

	return makeValue(dataAtom, percent, output);
}

ComponentResult Tween::makeValue(Atom dataAtom, Fixed percent, TweenOutput &output) {
	if (_tweener)
		return _tweener->doTween(percent, output);

	if (_type < kTweenShort || _type > kTweenFixedPoint)
		return kNoErr;

	uint32 size = 0;
	const byte *data = _container.dataOf(dataAtom, size);
	return data ? tweenBuiltinValue(_type, data, size, percent, _version, output) : kParamErr;
}

} // End of namespace QuickTimeModern
