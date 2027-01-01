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

#include "video/quicktime/modern/timebase.h"

#include "common/textconsole.h"
#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/errors.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The range of a time base that nobody bounded: the whole of 64 bits
const int64 kTimeMin = (int64)((uint64)1 << 63);
const int64 kTimeMax = (int64)(((uint64)1 << 63) - 1);

// A chain of time bases is at most this deep, the time base itself included
const uint kMaxChainDepth = 10;

// The type of the callbacks that the deferred rate of 5.02 arms: at time, at interrupt time and
// deferred
const uint16 kDeferredRateType = 0xC001;

// The time scale of the moment at which a deferred rate takes effect, as the latency time base
// counts it
const TimeScale kDeferredRateScale = 100000;

// The deepest turns of a loop inside one another that are followed
const int kMaxFoldDepth = 32;

// The most timers that one poll fires: a callback that arms itself at a time that has passed would
// go on for ever
const uint kMaxTimerRounds = 100000;

int64 wrapAdd(int64 a, int64 b) {
	return (int64)((uint64)a + (uint64)b);
}

int64 wrapSub(int64 a, int64 b) {
	return (int64)((uint64)a - (uint64)b);
}

int64 wrapNeg(int64 a) {
	return (int64)((uint64)0 - (uint64)a);
}

// The wide arithmetic of QuickTime: 64 bit numbers as a high and a low word, divided and scaled in
// 32 bit words as the original does. Its rounding at the ends of the range is part of its answers,
// so it is kept.
struct Wide {
	int32 hi;
	uint32 lo;
};

Wide toWide(int64 value) {
	Wide wide;
	wide.hi = (int32)(value >> 32);
	wide.lo = (uint32)value;
	return wide;
}

int64 fromWide(const Wide &wide) {
	return (int64)(((uint64)(uint32)wide.hi << 32) | wide.lo);
}

void wideNegate(Wide &wide) {
	const uint32 low = (uint32)0 - wide.lo;
	wide.lo = low;
	wide.hi = low != 0 ? (int32)~(uint32)wide.hi : (int32)((uint32)0 - (uint32)wide.hi);
}

void wideAdd(const Wide &source, Wide &destination) {
	const uint32 sum = destination.lo + source.lo;
	uint32 carried = (uint32)source.hi;
	if (source.lo > sum)
		carried++;

	destination.lo = sum;
	destination.hi = (int32)((uint32)destination.hi + carried);
}

Wide wideMultiply(int32 a, int32 b) {
	return toWide((int64)a * b);
}

// Shift to the right by count bits and round to the nearest, half up; a count of 0 or less shifts
// to the left
void wideShiftRounded(Wide &wide, int16 count) {
	const int32 high = wide.hi;
	const uint32 low = wide.lo;

	if (count <= 0) {
		const int16 left = (int16)(uint16)((uint32)0 - (uint16)count);
		if (left == 0)
			return;

		if (left <= 32) {
			const uint8 shift = (uint8)left;
			wide.lo = low << (shift & 31);
			wide.hi = (int32)(((uint32)high << (shift & 31)) | (low >> ((uint8)(32 - shift) & 31)));
		} else {
			wide.hi = (int32)(low << ((uint8)(left - 32) & 31));
			wide.lo = 0;
		}

		return;
	}

	if (count <= 32) {
		const uint8 shift = (uint8)count;
		const uint8 complement = (uint8)(32 - shift);
		const int32 shiftedHigh = high >> (shift & 31);
		uint32 combined = (low >> (shift & 31)) | ((uint32)high << (complement & 31));
		const uint32 roundBits = low << (complement & 31);
		wide.hi = shiftedHigh;
		wide.lo = combined;
		if ((int32)roundBits < 0) {
			wide.lo = ++combined;
			if (combined == 0)
				wide.hi = (int32)((uint32)shiftedHigh + 1u);
		}

		return;
	}

	const uint8 shift = (uint8)count;
	const int32 signExtension = high < 0 ? -1 : 0;
	uint32 shifted = (uint32)(high >> ((uint8)(shift - 32) & 31));
	const uint32 roundBits = (uint32)high << ((uint8)(64 - shift) & 31);
	wide.hi = signExtension;
	wide.lo = shifted;
	if ((int32)roundBits < 0) {
		wide.lo = ++shifted;
		if (shifted == 0)
			wide.hi = (int32)((uint32)signExtension + 1u);
	}
}

// numerator / denominator: rounded to the nearest, or with the remainder when one is asked for. A
// quotient that does not fit in 31 bits is the largest (or smallest) number, and the remainder then
// 0x80000000.
int32 compDivide(const Wide &numerator, int32 denominator, int32 *remainder) {
	uint32 high = (uint32)numerator.hi;
	uint32 low = numerator.lo;
	bool remainderNegative = false;
	bool quotientNegative = false;
	uint32 divisor = (uint32)denominator;

	if ((int32)high < 0) {
		low = (uint32)0 - low;
		remainderNegative = true;
		quotientNegative = true;
		high = low != 0 ? ~high : (uint32)0 - high;
	}

	if (denominator < 0) {
		quotientNegative = !quotientNegative;
		divisor = (uint32)0 - divisor;
	}

	uint32 quotient = 0;
	uint32 quotientBit = 0x40000000u;
	uint32 divisorHigh = divisor >> 1;
	uint32 divisorLow = (divisor & 1u) << 31;

	if (!remainder) {
		low += divisorHigh;
		high += low < divisorHigh;
	}

	if (divisorHigh < high || (divisorHigh == high && divisorLow <= low)) {
		if (remainder)
			*remainder = (int32)0x80000000u;

		return quotientNegative ? (int32)0x80000000u : 0x7FFFFFFF;
	}

	while (high != 0) {
		divisorLow >>= 1;
		if (divisorHigh & 1u)
			divisorLow += 0x80000000u;

		divisorHigh >>= 1;
		bool subtract = true;
		if (divisorHigh >= high) {
			if (divisorHigh != high || divisorLow > low)
				subtract = false;
			else
				high = 0;
		} else {
			high -= divisorHigh;
			high -= low < divisorLow;
		}

		if (subtract) {
			low -= divisorLow;
			quotient += quotientBit;
		}

		quotientBit >>= 1;
		if (quotientBit == 0)
			break;
	}

	if (low >= divisor) {
		quotient += low / divisor;
		if (remainder)
			low %= divisor;
	}

	if (remainder)
		*remainder = (int32)(remainderNegative ? (uint32)0 - low : low);

	return quotientNegative ? (int32)((uint32)0 - quotient) : (int32)quotient;
}

int32 unsignedMulDivide(uint32 multiplicand, uint32 multiplier, uint32 divisor) {
	if (divisor != 0) {
		const uint64 product = (uint64)multiplicand * multiplier;
		if ((uint32)(product >> 32) < divisor)
			return (int32)(uint32)(product / divisor);
	}

	return 0x7FFFFFFF;
}

// The product of a wide number and a 32 bit factor, divided by a 32 bit divisor in two steps: the
// high part of the product first, then the low part with what was left. Without round the quotient
// is cut and the remainder given; with it the division rounds to the nearest.
void wideProductDivide(Wide &value, int32 multiplier, int32 divisor, bool round, int32 *remainder) {
	Wide high = wideMultiply(value.hi, multiplier);
	Wide low = wideMultiply((int32)value.lo, multiplier);
	if ((int32)value.lo < 0)
		low.hi = (int32)((uint32)low.hi + (uint32)multiplier);

	Wide carry;
	carry.lo = (uint32)low.hi;
	carry.hi = 0;
	wideAdd(carry, high);
	int32 highRemainder = 0;
	value.hi = compDivide(high, divisor, &highRemainder);
	low.hi = highRemainder;

	uint32 probe = ((int32)low.lo < 0 ? 1u : 0u) + (uint32)low.hi;
	probe += probe;
	if (probe >= (uint32)divisor) {
		// The rest does not fit one division: half of it is divided, and the part that this leaves
		// is added
		const uint32 oddBit = low.lo & 1u;
		wideShiftRounded(low, 1);
		int32 halfRemainder = 0;
		const int32 halfQuotient = compDivide(low, divisor, &halfRemainder);
		value.lo = (uint32)halfQuotient + (uint32)halfQuotient;
		const uint32 combined = oddBit + (uint32)halfRemainder * 2u;
		if (round) {
			carry.lo = combined;
			carry.hi = 0;
			value.lo += (uint32)compDivide(carry, divisor, nullptr);
		} else {
			// The remainder that is told is the one before the last division
			value.lo += combined / (uint32)divisor;
			if (remainder)
				*remainder = (int32)combined;
		}
	} else if (round) {
		value.lo = (uint32)compDivide(low, divisor, nullptr);
	} else {
		int32 lowRemainder = 0;
		value.lo = (uint32)compDivide(low, divisor, &lowRemainder);
		if (remainder)
			*remainder = lowRemainder;
	}
}

// value * multiplier / divisor, cut toward zero, and what the division left
void compMulDivTrunc(Wide &value, int32 multiplier, int32 divisor, int32 *remainder) {
	if (divisor == 0) {
		value.hi = 0x7FFFFFFF;
		value.lo = 0x7FFFFFFFu;
		return;
	}

	if (divisor == multiplier)
		return;

	if ((uint32)multiplier + (uint32)divisor == 0) {
		wideNegate(value);
		return;
	}

	bool negate = false;
	if (value.hi < 0) {
		negate = true;
		wideNegate(value);
	}

	uint32 absoluteMultiplier = (uint32)multiplier;
	uint32 absoluteDivisor = (uint32)divisor;
	if (multiplier < 0) {
		negate = !negate;
		absoluteMultiplier = (uint32)0 - (uint32)multiplier;
	}

	if (divisor < 0) {
		negate = !negate;
		absoluteDivisor = (uint32)0 - (uint32)divisor;
	}

	int32 left = 0;
	if (value.hi == 0 && value.lo < 0x8000u && absoluteMultiplier < 0x10000u) {
		const Wide product = wideMultiply((int32)value.lo, (int32)absoluteMultiplier);
		value.lo = (uint32)compDivide(product, (int32)absoluteDivisor, &left);
	} else {
		wideProductDivide(value, (int32)absoluteMultiplier, (int32)absoluteDivisor, false, &left);
	}

	if (negate)
		wideNegate(value);

	if (remainder)
		*remainder = left;
}

int sign64(int64 value) {
	return value < 0 ? -1 : (value > 0 ? 1 : 0);
}

} // End of anonymous namespace

int64 convertTimeScale(int64 value, TimeScale from, TimeScale to) {
	if (from == 0)
		return 0;

	Wide wide = toWide(value);
	int32 remainder = 0;
	compMulDivTrunc(wide, to, from, &remainder);

	// The scale grows and the division left something: one more
	if (to > from && remainder != 0) {
		if (wide.lo++ == 0xFFFFFFFFu)
			wide.hi = (int32)((uint32)wide.hi + 1u);
	}

	return fromWide(wide);
}

TimeValue clampTime(int64 value) {
	const int32 high = (int32)(value >> 32);
	if (high == 0 || high == -1)
		return (TimeValue)(uint32)value;

	return high < 0 ? (TimeValue)0x80000000u : 0x7FFFFFFF;
}

int64 scaleByRate(int64 value, Fixed rate) {
	Wide wide = toWide(value);
	compMulDivTrunc(wide, rate, 0x10000, nullptr);
	return fromWide(wide);
}

int64 mulDivTimeValue(int64 value, Fixed rate) {
	if (rate == 0x10000)
		return value;

	if (rate == 0)
		return 0;

	const Wide wide = toWide(value);
	const int32 high = (int32)((uint32)wide.hi + ((int32)wide.lo < 0 ? 1u : 0u));

	Wide result = wideMultiply((int32)wide.lo, rate);
	wideShiftRounded(result, 16);

	// What the high word adds: its product with the rate, shifted back up by 16 bits
	Wide extra;
	if (high == -1 || high == 1) {
		extra.lo = (uint32)rate;
		extra.hi = rate < 0 ? -1 : 0;
		wideShiftRounded(extra, -16);
		if (high == -1)
			wideNegate(extra);

		wideAdd(extra, result);
	} else if (high != 0) {
		extra = wideMultiply(high, rate);
		wideShiftRounded(extra, -16);
		wideAdd(extra, result);
	}

	return fromWide(result);
}

int64 wideScale(int64 value, int32 scale, int32 divisor) {
	Wide wide = toWide(value);
	if (divisor == 0) {
		wide.lo = 0xFFFFFFFFu;
		wide.hi = 0x7FFFFFFF;
		return fromWide(wide);
	}

	if (divisor == scale)
		return value;

	if ((uint32)scale + (uint32)divisor == 0) {
		wideNegate(wide);
		return fromWide(wide);
	}

	bool negate = false;
	if (wide.hi < 0) {
		negate = true;
		wideNegate(wide);
	}

	uint32 absoluteScale = (uint32)scale;
	uint32 absoluteDivisor = (uint32)divisor;
	if (scale < 0) {
		negate = !negate;
		absoluteScale = (uint32)0 - (uint32)scale;
	}

	if (divisor < 0) {
		negate = !negate;
		absoluteDivisor = (uint32)0 - (uint32)divisor;
	}

	// Small operands are multiplied and cut, the others rounded
	if (wide.hi == 0 && (wide.lo & 0xFFFF8000u) == 0 && (absoluteScale & 0xFFFF0000u) == 0)
		wide.lo = (uint32)unsignedMulDivide(wide.lo, absoluteScale, absoluteDivisor);
	else
		wideProductDivide(wide, (int32)absoluteScale, (int32)absoluteDivisor, true, nullptr);

	if (negate)
		wideNegate(wide);

	return fromWide(wide);
}

CallBack::CallBack(TimeBase &timeBase, uint16 type) : _timeBase(&timeBase), _type(type), _armed(false), _queued(false), _dispatchDue(false), _listed(false),
		_rearm(false), _noClockPart(false), _clockArmed(false), _timer(false), _order(0), _wake(0), _proc(nullptr), _refCon(nullptr),
		_trigger(0), _value(0), _scale(0), _target(0), _targetRate(0), _bound(0), _startTime(0), _stopTime(0) {
}

bool CallBack::wantsRate() const {
	const uint16 type = baseType();
	return type == kCallBackAtTime || type == kCallBackAtRate || type == kCallBackAtExtremes;
}

bool CallBack::wantsTime() const {
	const uint16 type = baseType();
	return type == kCallBackAtTime || type == kCallBackAtTimeJump || type == kCallBackAtExtremes;
}

ComponentResult CallBack::callMeWhen(CallBackProc proc, void *refCon, int32 trigger, int64 value, TimeScale scale) {
	if (!proc || _armed)
		return kParamErr;

	_proc = proc;
	_refCon = refCon;
	_armed = true;
	_queued = false;
	_dispatchDue = false;
	_trigger = trigger;
	_value = value;
	_scale = scale;

	if (!_noClockPart)
		clockArm(trigger, value, scale);

	return kNoErr;
}

void CallBack::cancel() {
	if (!_armed)
		return;

	_armed = false;
	if (_queued) {
		_timeBase->_set.dequeue(this);
		_queued = false;
	} else if (!_noClockPart) {
		clockCancel();
	}
}

void CallBack::clockArm(int32 trigger, int64 value, TimeScale scale) {
	_clockArmed = true;
	_timer = false;
	_listed = true;

	switch (baseType()) {
	case kCallBackAtTime:
		_target = convertTimeScale(value, scale ? scale : _timeBase->_timeScale, _timeBase->_timeScale);
		schedule();
		break;
	case kCallBackAtRate:
		_targetRate = (Fixed)value;
		break;
	case kCallBackAtExtremes:
		_bound = (uint16)trigger;
		refreshBounds(true, true);
		schedule();
		break;
	default:
		break;
	}
}

void CallBack::clockCancel() {
	_timer = false;
	_clockArmed = false;
	_listed = false;
}

void CallBack::refreshBounds(bool start, bool stop) {
	if (start)
		_startTime = _timeBase->_startTime;

	if (stop)
		_stopTime = _timeBase->_stopTime;
}

// The delay of the timer of a callback in microseconds: the distance of the time from the target
// divided by the rate. The original counts it in microseconds when they fit in 31 bits and in
// milliseconds beyond. The delay is rounded the way that the arithmetic of the time bases rounds,
// so a timer can go off a microsecond before or after the exact moment, and the procedure sees the
// time base a little off its target.
int64 CallBack::timerDelay(int64 current, Fixed rate) const {
	int64 value = wideScale(wrapSub(current, _target), 0x10000, rate);
	value = convertTimeScale(value, _timeBase->_timeScale, kClockTimeScale);
	if (value < 0)
		value = wrapNeg(value);

	if (value > 0 && value <= 0x7FFFFFFF)
		return value;

	const int32 milliseconds = (int32)(uint32)convertTimeScale(value, kClockTimeScale, 1000);
	return milliseconds < 0 ? -(int64)milliseconds : (int64)milliseconds * 1000;
}

// A callback that waits for a time is a timer: the moment of the clock at which the time base
// reaches the target. A poll fires the timers that the clock has passed. Nothing is set when the
// rate is 0, when the target is behind the time in the direction of play, or when the trigger does
// not ask for that direction. A target that has passed already in the direction that the trigger
// asks for goes off at once: at the time of the clock that the callback was armed.
void CallBack::schedule() {
	_timer = false;
	if (!_clockArmed)
		return;

	const Fixed rate = _timeBase->effectiveRate();
	if (rate == 0)
		return;

	const bool extremes = baseType() == kCallBackAtExtremes;
	int64 source;
	if (extremes) {
		if ((_bound & kTriggerAtStart) && rate < 0)
			source = _startTime;
		else if ((_bound & kTriggerAtStop) && rate > 0)
			source = _stopTime;
		else
			return;

		_target = source;
	} else {
		source = _target;
	}

	const int64 current = _timeBase->getTime64(0);
	const int position = sign64(wrapSub(source, current));
	const uint16 trigger = (uint16)_trigger;
	bool immediate = false;
	int direction;
	if (extremes) {
		direction = 0;
		if (trigger & kTriggerAtStart)
			direction = 2;

		if (trigger & kTriggerAtStop)
			direction |= 1;
	} else {
		direction = (uint8)trigger;
		if ((trigger & kTriggerTimeFwd) && rate > 0 && position < 0)
			immediate = true;
		else if ((trigger & kTriggerTimeBwd) && rate < 0 && position > 0)
			immediate = true;
	}

	if (!immediate) {
		switch (direction & 3) {
		case 1:
			if (rate <= 0 || position < 0)
				return;

			break;
		case 2:
			if (rate >= 0 || position > 0)
				return;

			break;
		case 3:
			if ((rate > 0 && position < 0) || (rate < 0 && position > 0))
				return;

			break;
		default:
			return;
		}
	}

	int64 now = 0;
	if (!_timeBase->readRootClock(now))
		return;

	_wake = now + (immediate ? 0 : timerDelay(current, rate));
	_timer = true;
	_order = _timeBase->_set.nextTimerOrder();
}

bool CallBack::isDue(int64 now) const {
	return _timer && now >= _wake;
}

void CallBack::rateChanged() {
	const uint16 type = baseType();
	if (type == kCallBackAtTime || type == kCallBackAtExtremes)
		schedule();
	else if (type == kCallBackAtRate)
		evaluateRate();
}

void CallBack::timeChanged() {
	const uint16 type = baseType();
	if (type == kCallBackAtTime || type == kCallBackAtExtremes)
		schedule();
	else if (type == kCallBackAtTimeJump)
		execute();
}

void CallBack::boundsChanged(bool start, bool stop) {
	refreshBounds(start, stop);
	schedule();
}

// The rate callback fires when the rate that the time base has now compares to the rate that the
// callback was armed with the way the trigger says
void CallBack::evaluateRate() {
	if (!_clockArmed)
		return;

	const int32 difference = (int32)((uint32)_timeBase->rate() - (uint32)_targetRate);
	bool fire = false;
	switch (_trigger & 0x1C) {
	case kTriggerRateChange:
		fire = true;
		break;
	case kTriggerRateLT:
		fire = difference < 0;
		break;
	case kTriggerRateGT:
		fire = difference > 0;
		break;
	case kTriggerRateEqual:
		fire = difference == 0;
		break;
	case kTriggerRateLTE:
		fire = difference <= 0;
		break;
	case kTriggerRateGTE:
		fire = difference >= 0;
		break;
	case kTriggerRateNotEqual:
		fire = difference != 0;
		break;
	default:
		break;
	}

	if (fire)
		execute();
}

// A callback of the interrupt type runs its procedure now, unless its time base is being updated;
// any other waits in the queue of the set for the next dispatch
void CallBack::execute() {
	if (!_armed)
		return;

	cancel();
	if (!isInterrupt() || _timeBase->_updateDepth != 0) {
		_armed = true;
		_queued = true;
		_timeBase->_set.enqueue(this);
		return;
	}

	_proc(this, _refCon);
}

// The procedure of a callback that waits for the disposal of its time base runs now, whatever its
// type says. The original queues one that is not of the interrupt type, and then waits for ever for
// the queue to be emptied.
void CallBack::runAtDispose() {
	CallBackProc proc = _proc;
	void *refCon = _refCon;
	cancel();
	proc(this, refCon);
}

TimeBase::TimeBase(TimeBaseSet &set, ClockSource *source) : _set(set), _clock(source), _master(nullptr), _timeScale(kClockTimeScale), _rate(0),
		_masterAnchor(0), _localAnchor(0), _value(0), _startTime(kTimeMin), _stopTime(kTimeMax), _flags(0), _updateDepth(0), _foldDepth(0),
		_foldLimit(false), _cacheValid(false), _cacheRoot(0), _rateRefCon(0), _offsetValue(0), _offsetScale(0), _deferredRate(0),
		_deferredRatePending(false), _offsetMaster(nullptr), _latency(nullptr), _offsetCallBack(nullptr) {
	ClockTime now;
	if (_clock && readClock(now)) {
		_timeScale = now.scale;
		_masterAnchor = now.value;
	}

	anchorAt(_masterAnchor, 0);

	if (_clock)
		_clock->attach(this);
}

TimeBase::~TimeBase() {
	for (uint i = 0; i < _callbacks.size(); i++)
		delete _callbacks[i];
}

bool TimeBase::readClock(ClockTime &time) const {
	if (!_clock || !_clock->read(time))
		return false;

	// A callback that runs as if its time had just come sees the clock as it was then
	const int64 rewind = _set.rewind();
	if (rewind != 0)
		time.value = wrapSub(time.value, convertTimeScale(rewind, kClockTimeScale, time.scale));

	return true;
}

// The clock at the end of the chain of masters, in microseconds
bool TimeBase::readRootClock(int64 &microseconds) const {
	const TimeBase *root = this;
	while (root->_master)
		root = root->_master;

	ClockTime time;
	if (!root->readClock(time))
		return false;

	microseconds = convertTimeScale(time.value, time.scale, kClockTimeScale);
	return true;
}

// What the master says: the time of its time base (the one it hands out, or the unpinned one when
// the release chains them), or the reading of the clock. Reading a time base refreshes it.
bool TimeBase::readMaster(Reading &reading, bool unpinned) {
	if (!_master) {
		ClockTime time;
		if (!readClock(time))
			return false;

		reading.value = time.value;
		reading.scale = time.scale;
		return true;
	}

	if (unpinned && _set.version() >= kVersion4_12) {
		TimeRecord record;
		_master->status(&record);
		reading.value = record.value;
		reading.scale = record.scale;
	} else {
		reading.value = _master->readTime();
		reading.scale = _master->_timeScale;
	}

	return true;
}

// The time of the time base at the clock of now: the master's time times the rate plus the anchor,
// cut by the range or folded into it by the loop flags. Nothing is changed here; applyFold() makes
// what a fold needs.
bool TimeBase::evaluate(Evaluation &evaluation, bool unpinned) {
	Reading master;
	if (!readMaster(master, unpinned))
		return false;

	evaluation = Evaluation();
	evaluation.scale = master.scale;
	evaluation.masterValue = master.value;
	evaluation.raw = wrapAdd(mulDivTimeValue(master.value, _rate), _localAnchor);
	int64 time = evaluation.raw;

	if ((_flags & (kLoopTimeBase | kPalindromeLoopTimeBase)) == 0) {
		evaluation.unpinned = time;
		if (time >= _startTime) {
			if (time >= _stopTime) {
				evaluation.status = kTimeBaseAfterStopTime;
				time = _stopTime;
			}
		} else {
			evaluation.status = kTimeBaseBeforeStartTime;
			time = _startTime;
		}
	} else {
		const uint64 length = (uint64)_stopTime - (uint64)_startTime;
		if (length == 0) {
			time = _startTime;
		} else if (time < _startTime) {
			const uint64 distance = (uint64)_startTime - (uint64)time;
			const uint64 turns = distance / length + (distance % length != 0 ? 1 : 0);
			time = (int64)((uint64)time + turns * length);
			evaluation.folded = true;
			evaluation.reflected = (turns & 1) != 0;
		} else if (time >= _stopTime) {
			const uint64 turns = ((uint64)time - (uint64)_stopTime) / length + 1;
			time = (int64)((uint64)time - turns * length);
			evaluation.folded = true;
			evaluation.reflected = (turns & 1) != 0;
		}

		if (evaluation.folded) {
			if (_flags & kPalindromeLoopTimeBase) {
				if (evaluation.reflected)
					time = wrapAdd(wrapNeg(wrapSub(time, _startTime)), _stopTime);
			} else {
				evaluation.reflected = false;
			}
		}

		evaluation.unpinned = time;
	}

	evaluation.current = time;
	return true;
}

// The loop moved the time: the anchor follows, the callbacks are told that the time jumped, and a
// palindrome turns the rate around. 5.02 turns the rate first.
void TimeBase::applyFold(const Evaluation &evaluation) {
	if (_set.version() >= kVersion5_02 && evaluation.reflected) {
		_rate = (Fixed)((uint32)0 - (uint32)_rate);
		_rateRefCon = 0;
		anchorAt(evaluation.masterValue, evaluation.current);
		_cacheValid = false;
		refreshHierarchyAndDispatch();
		notifyRateChanged();
		return;
	}

	anchorAt(evaluation.masterValue, evaluation.current);
	refreshHierarchyAndDispatch();
	if (evaluation.reflected)
		setRate((Fixed)((uint32)0 - (uint32)_rate));
}

int16 TimeBase::refresh(TimeRecord *unpinned) {
	Evaluation evaluation;
	if (!evaluate(evaluation, unpinned != nullptr)) {
		if (unpinned) {
			unpinned->value = _value;
			unpinned->scale = _timeScale;
			unpinned->base = this;
		}

		return 0;
	}

	_timeScale = evaluation.scale;
	_masterAnchor = evaluation.masterValue;

	// Turning the time around reads the time base again, and a read can find it out of its range
	// once more (the master that it follows hands out another time then), so the turns go inside
	// one another. A palindrome that is turned exactly at its end finds itself out of range every
	// time, which the original follows until it runs out of stack: here the turns stop at a depth,
	// and the time is where the last one put it.
	if (evaluation.folded && !_foldLimit) {
		if (_foldDepth >= kMaxFoldDepth) {
			_foldLimit = true;
		} else {
			_foldDepth++;
			applyFold(evaluation);
			if (--_foldDepth == 0)
				_foldLimit = false;
		}
	}

	if (unpinned) {
		unpinned->value = evaluation.unpinned;
		unpinned->scale = _timeScale;
		unpinned->base = this;
	}

	_value = evaluation.current;
	return evaluation.status;
}

void TimeBase::anchorAt(int64 masterValue, int64 current) {
	_localAnchor = wrapSub(current, mulDivTimeValue(masterValue, _rate));
}

// Make `current` the time now: the anchor is worked out from the master's time, and every callback
// is told
void TimeBase::setAnchor(int64 current) {
	adjustUpdateDepth(1);

	int64 masterValue;
	if (_master) {
		masterValue = _master->getTime64(_timeScale);
	} else if (_clock) {
		ClockTime now;
		masterValue = readClock(now) ? now.value : 0;
	} else {
		masterValue = current;
	}

	anchorAt(masterValue, current);
	_value = current;
	refresh(nullptr);
	refreshHierarchyCallBacks();
	adjustUpdateDepth(-1);
	_set.dispatchPending(1);
}

void TimeBase::adjustUpdateDepth(int delta) {
	_cacheValid = false;
	_updateDepth += delta;
	for (uint i = 0; i < _children.size(); i++)
		_children[i]->adjustUpdateDepth(delta);
}

TimeValue TimeBase::buildRecord(int64 value, TimeScale scale, TimeRecord *record) const {
	if (scale)
		value = convertTimeScale(value, _timeScale, scale);

	if (record) {
		record->value = value;
		record->scale = scale ? scale : _timeScale;
		record->base = this;
	}

	return clampTime(value);
}

// The time of the time base now. One that stands still (its own rate is 0) is read once and then
// answers the same until something that can change it clears the answer: the time it is in does not
// depend on its master, so the master is not read again, which would turn the master's loop one
// more time.
int64 TimeBase::readTime() {
	if (_cacheValid && _rate == 0)
		return _cacheRoot;

	refresh(nullptr);
	if (_rate == 0 && !_cacheValid) {
		_cacheValid = true;
		_cacheRoot = _value;
	}

	return _value;
}

TimeValue TimeBase::getTime(TimeScale scale, TimeRecord *record) {
	return buildRecord(readTime(), scale, record);
}

int64 TimeBase::getTime64(TimeScale scale) {
	const int64 value = readTime();
	return scale ? convertTimeScale(value, _timeScale, scale) : value;
}

void TimeBase::setValue(TimeValue value, TimeScale scale) {
	if (_flags & kMaintainTimeBaseZero)
		return;

	refresh(nullptr);
	const TimeScale valueScale = scale ? scale : _timeScale;
	setAnchor(convertTimeScale((int64)value, valueScale, _timeScale));

	if (_set.version() >= kVersion5_02 && !_offsets.empty()) {
		for (uint i = 0; i < _offsets.size(); i++)
			_offsets[i]->setValue(value, valueScale);

		_latency->setValue(value, valueScale);
	}
}

void TimeBase::setTime(const TimeRecord &record) {
	if (_flags & kMaintainTimeBaseZero)
		return;

	TimeRecord time = record;
	convertTime(time);
	time.value = convertTimeScale(time.value, time.scale, _timeScale);
	time.scale = _timeScale;
	setAnchor(time.value);

	if (_set.version() >= kVersion5_02 && !_offsets.empty()) {
		const TimeScale scale = record.scale ? record.scale : _timeScale;
		for (uint i = 0; i < _offsets.size(); i++)
			_offsets[i]->setAnchor(convertTimeScale(record.value, scale, _offsets[i]->_timeScale));

		_latency->setAnchor(convertTimeScale(record.value, scale, _latency->_timeScale));
	}
}

// The chain of masters from a time base up: how deep it is, and the clock component of the time
// base at its end
TimeBase::ChainEnd TimeBase::chainEnd() const {
	ChainEnd end;
	const TimeBase *root = this;
	for (const TimeBase *cursor = this; cursor; cursor = cursor->_master) {
		end.depth++;
		root = cursor;
	}

	end.clockId = root->_clock ? Component::componentOf(root->_clock->instance()) : 0;
	return end;
}

// The rate and the offset that take a time of the master `depth` levels up to the time of this time
// base: time = rate * master time + offset
void TimeBase::accumulateChain(uint depth, Fixed &rate, int64 &offset) const {
	offset = 0;
	rate = 0x10000;
	const TimeBase *cursor = this;
	for (uint i = 0; i < depth && cursor; i++) {
		offset = wrapAdd(offset, mulDivTimeValue(cursor->_localAnchor, rate));
		rate = fixMul(rate, cursor->_rate);
		cursor = cursor->_master;
	}
}

void TimeBase::convertTime(TimeRecord &time) {
	if (!time.base)
		time.base = this;

	if (!time.scale)
		time.scale = time.base->_timeScale;

	if (time.base == this)
		return;

	time.value = convertTimeScale(time.value, time.scale, _timeScale);
	time.scale = _timeScale;

	TimeBase *oldBase = const_cast<TimeBase *>(time.base);
	const ChainEnd oldEnd = oldBase->chainEnd();
	const ChainEnd newEnd = chainEnd();

	if (oldEnd.clockId != newEnd.clockId) {
		// Two clocks: through the times that the time bases are at now
		TimeRecord oldNow;
		TimeRecord newNow;
		oldBase->getTime(0, &oldNow);
		getTime(0, &newNow);
		oldNow.value = wrapSub(oldNow.value, convertTimeScale(time.value, time.scale, oldNow.scale));
		oldNow.value = wideScale(oldNow.value, effectiveRate(), oldBase->effectiveRate());
		oldNow.value = convertTimeScale(oldNow.value, oldNow.scale, newNow.scale);
		newNow.value = wrapSub(newNow.value, oldNow.value);
		time = newNow;
		return;
	}

	// One clock: up the chain of each to the level where they meet, then down again
	const TimeBase *newCursor = this;
	const TimeBase *oldCursor = oldBase;
	uint remaining;
	if (oldEnd.depth > newEnd.depth) {
		for (uint i = newEnd.depth; i < oldEnd.depth; i++)
			oldCursor = oldCursor->_master;

		remaining = newEnd.depth;
	} else {
		for (uint i = oldEnd.depth; i < newEnd.depth; i++)
			newCursor = newCursor->_master;

		remaining = oldEnd.depth;
	}

	while (remaining && newCursor && oldCursor) {
		if (newCursor->_master == oldCursor->_master && newCursor->_clock.get() == oldCursor->_clock.get())
			break;

		remaining--;
		oldCursor = oldCursor->_master;
		newCursor = newCursor->_master;
	}

	Fixed oldRate;
	Fixed newRate;
	int64 oldOffset;
	int64 newOffset;
	oldBase->accumulateChain(oldEnd.depth - remaining, oldRate, oldOffset);
	accumulateChain(newEnd.depth - remaining, newRate, newOffset);
	time.value = wrapSub(time.value, oldOffset);
	time.value = wideScale(time.value, newRate, oldRate);
	time.value = wrapAdd(time.value, newOffset);
	time.base = this;
}

Fixed TimeBase::effectiveRate() const {
	Fixed rate = _rate;
	const TimeBase *root = this;
	for (const TimeBase *cursor = _master; cursor; cursor = cursor->_master) {
		rate = fixMul(rate, cursor->_rate);
		root = cursor;
	}

	if (root->_clock) {
		const Fixed clockRate = root->_clock->rate();
		if (clockRate != 0x10000)
			rate = fixMul(rate, clockRate);
	}

	return rate;
}

void TimeBase::setRate(Fixed rate) {
	if (_set.version() < kVersion5_02) {
		setRateNow(rate);
		return;
	}

	const Fixed current = this->rate();
	if (rate == current)
		return;

	if (_offsets.empty()) {
		setRateNow(rate);
	} else if (current == 0) {
		startOffsetTimeBases(rate);
	} else if ((current > 0 && rate < 0) || (current < 0 && rate > 0)) {
		setOffsetTimeBasesRate(0);
		stopOffsetTimeBases();
		startOffsetTimeBases(rate);
	} else {
		setOffsetTimeBasesRate(rate);
		if (rate == 0)
			stopOffsetTimeBases();
	}
}

// The rate changes now, without the offset time bases of 5.02: the time is read first so that it
// does not jump
void TimeBase::setRateNow(Fixed rate) {
	if (rate == _rate)
		return;

	refresh(nullptr);
	_rate = rate;
	_rateRefCon = 0;
	anchorAt(_masterAnchor, _value);
	_cacheValid = false;
	notifyRateChanged();
}

TimeValue TimeBase::getStartTime(TimeScale scale, TimeRecord *record) const {
	return buildRecord(_startTime, scale, record);
}

TimeValue TimeBase::getStopTime(TimeScale scale, TimeRecord *record) const {
	return buildRecord(_stopTime, scale, record);
}

void TimeBase::setStartTime(const TimeRecord &record) {
	TimeRecord time = record;
	convertTime(time);
	time.value = convertTimeScale(time.value, time.scale, _timeScale);
	time.scale = _timeScale;

	const int64 current = getTime64(0);
	_startTime = time.value;
	if (current >= time.value)
		refresh(nullptr);
	else
		setTime(time);

	notifyBoundsChanged(true, false);

	if (_set.version() < kVersion5_02)
		return;

	for (uint i = 0; i < _offsets.size(); i++) {
		TimeBase *offset = _offsets[i];
		TimeRecord start = record;
		start.value = convertTimeScale(start.value, start.scale, offset->_timeScale);
		start.scale = offset->_timeScale;
		const int64 now = offset->getTime64(0);
		offset->_startTime = start.value;
		if (now >= start.value)
			offset->refresh(nullptr);
		else
			offset->setTime(start);
	}
}

void TimeBase::setStopTime(const TimeRecord &record) {
	TimeRecord time = record;
	convertTime(time);
	time.value = convertTimeScale(time.value, time.scale, _timeScale);
	time.scale = _timeScale;

	const int64 current = getTime64(0);
	_stopTime = time.value;
	if (current <= time.value)
		refresh(nullptr);
	else
		setTime(time);

	notifyBoundsChanged(false, true);

	if (_set.version() < kVersion5_02)
		return;

	for (uint i = 0; i < _offsets.size(); i++) {
		TimeBase *offset = _offsets[i];
		TimeRecord stop = record;
		if (offset->_offsetValue < 0) {
			// The stop time of the master is the stop time of the offset time base seen from its
			// own clock
			stop.value = wrapAdd(stop.value, convertTimeScale(wrapNeg(offset->_offsetValue), offset->_offsetScale, stop.scale));
		}

		stop.value = convertTimeScale(stop.value, stop.scale, offset->_timeScale);
		stop.scale = offset->_timeScale;
		const int64 now = offset->getTime64(0);
		offset->_stopTime = stop.value;
		if (now <= stop.value)
			offset->refresh(nullptr);
		else
			offset->setTime(stop);
	}
}

void TimeBase::setFlags(uint16 flags) {
	refresh(nullptr);
	_flags = flags;
}

int16 TimeBase::status(TimeRecord *unpinned) {
	int16 result = refresh(unpinned);

	// A time base that waits for its deferred rate has not reached its stop time until the rate it
	// will run at gets there
	if (_set.version() >= kVersion5_02 && (result & kTimeBaseAfterStopTime) && _deferredRatePending) {
		ClockTime now;
		if (readClock(now)) {
			const int64 scaled = mulDivTimeValue(now.value, _deferredRate);
			if (scaled < _stopTime)
				result = (int16)(result & ~kTimeBaseAfterStopTime);
		}
	}

	return result;
}

const TimeBase *TimeBase::clockOwner() const {
	for (const TimeBase *cursor = this; cursor; cursor = cursor->_master) {
		if (cursor->_clock)
			return cursor;
	}

	return nullptr;
}

// The master changed: the scale is the one of the clock at the end of the chain, the range follows
// it, and the anchor is chosen so that the time of the master at `slaveZero` is the time 0 of this
// time base
void TimeBase::rebase(const TimeRecord *slaveZero) {
	_cacheValid = false;
	const TimeScale oldScale = _timeScale;
	ClockTime clock;
	const TimeBase *owner = clockOwner();
	if (owner && owner->readClock(clock))
		_timeScale = clock.scale;

	_startTime = convertTimeScale(_startTime, oldScale, _timeScale);
	_stopTime = convertTimeScale(_stopTime, oldScale, _timeScale);

	if (slaveZero) {
		_localAnchor = slaveZero->value;
		if (slaveZero->scale)
			_localAnchor = convertTimeScale(_localAnchor, slaveZero->scale, _timeScale);

		_localAnchor = wrapNeg(_localAnchor);
	} else {
		_localAnchor = 0;
	}

	refresh(nullptr);
}

void TimeBase::addChild(TimeBase *child) {
	_children.insert_at(0, child);
}

void TimeBase::detachFromMaster() {
	if (!_master)
		return;

	for (uint i = 0; i < _master->_children.size(); i++) {
		if (_master->_children[i] == this) {
			_master->_children.remove_at(i);
			break;
		}
	}

	_master = nullptr;
}

void TimeBase::releaseClock() {
	if (_clock) {
		_clock->attach(nullptr);
		_clock.reset();
	}
}

void TimeBase::masterChanged() {
	_set.masterChanged(*this);
}

void TimeBase::setMasterTimeBase(TimeBase *master, const TimeRecord *slaveZero) {
	if (!master)
		return;

	// The new master may not be this time base or follow it, and the chain may not get deeper than
	// ten
	int depth = kMaxChainDepth;
	const TimeBase *cursor = master;
	while (cursor != this) {
		if (!cursor)
			break;

		depth--;
		cursor = cursor->_master;
		if (depth <= 0)
			return;
	}

	if (cursor == this)
		return;

	TimeRecord current;
	getTime(0, &current);
	detachHierarchyCallBacks();

	if (_clock)
		releaseClock();
	else if (_master)
		detachFromMaster();

	_master = master;
	master->addChild(this);
	rebase(slaveZero);
	setTime(current);
	reattachHierarchyCallBacks();
	refreshHierarchyAndDispatch();
	notifyRateChanged();

	if (_set.version() >= kVersion4_12)
		masterChanged();
}

void TimeBase::setMasterClock(ClockSource *source, const TimeRecord *slaveZero) {
	if (_set.version() >= kVersion5_02) {
		// The offset time bases follow the same clock, each on an instance of its own
		for (uint i = 0; i < _offsets.size(); i++) {
			ClockSource *copy = nullptr;
			if (source) {
				QuickTime::ComponentManager &manager = _set.components();
				QuickTime::ComponentInstance *instance = manager.open(Component::componentOf(source->instance()));
				if (instance)
					copy = new ClockSource(manager, instance);
			}

			_offsets[i]->setMasterClock(copy, slaveZero);
		}
	}

	if (!source) {
		source = ClockSource::openDefault(_set.components());
		if (!source)
			return;
	}

	TimeRecord current;
	getTime(0, &current);
	detachHierarchyCallBacks();

	if (_clock)
		releaseClock();
	else if (_master)
		detachFromMaster();

	_master = nullptr;
	_clock.reset(source);
	rebase(slaveZero);
	_clock->attach(this);
	setTime(current);
	reattachHierarchyCallBacks();

	if (_set.version() < kVersion4_12) {
		notifyBoundsChanged(true, true);
		refreshHierarchyAndDispatch();
		notifyRateChanged();
	} else {
		masterChanged();
	}
}

// Callbacks

Common::Array<CallBack *> TimeBase::listed() const {
	Common::Array<CallBack *> result;
	for (uint i = 0; i < _callbacks.size(); i++) {
		if (_callbacks[i]->_listed)
			result.push_back(_callbacks[i]);
	}

	return result;
}

CallBack *TimeBase::newCallBack(uint16 type) {
	if (!clockOwner())
		return nullptr;

	CallBack *callback = new CallBack(*this, type);
	const uint16 base = type & 0x3FFF;
	if (_set.version() >= kVersion4_12 && base == kCallBackAtDispose) {
		callback->_noClockPart = true;
	} else if (base < kCallBackAtTime || base > kCallBackAtExtremes) {
		delete callback;
		return nullptr;
	}

	_callbacks.push_back(callback);
	return callback;
}

void TimeBase::disposeCallBack(CallBack *callback) {
	for (uint i = 0; i < _callbacks.size(); i++) {
		if (_callbacks[i] == callback) {
			callback->cancel();
			_callbacks.remove_at(i);
			_set.discard(callback);
			return;
		}
	}
}

void TimeBase::notifyCallBacksRate() {
	const Common::Array<CallBack *> list = listed();
	for (uint i = 0; i < list.size(); i++) {
		if (list[i]->wantsRate())
			list[i]->rateChanged();
	}
}

void TimeBase::notifyCallBacksBounds(bool start, bool stop) {
	const Common::Array<CallBack *> list = listed();
	for (uint i = 0; i < list.size(); i++) {
		if (list[i]->baseType() == kCallBackAtExtremes)
			list[i]->boundsChanged(start, stop);
	}
}

// The callbacks of the time base and of the ones that follow it are told that the rate changed: the
// callbacks that fire wait in the queue until the update is over
void TimeBase::notifyRateChanged() {
	_cacheValid = false;
	_updateDepth++;
	notifyCallBacksRate();

	const Common::Array<TimeBase *> children = _children;
	for (uint i = 0; i < children.size(); i++)
		children[i]->notifyRateChanged();

	_updateDepth--;
	_set.dispatchPending(1);
}

void TimeBase::notifyBoundsChanged(bool start, bool stop) {
	_cacheValid = false;
	_updateDepth++;
	notifyCallBacksBounds(start, stop);

	const Common::Array<TimeBase *> children = _children;
	for (uint i = 0; i < children.size(); i++)
		children[i]->notifyBoundsChanged(start, stop);

	_updateDepth--;
	_set.dispatchPending(1);
}

// The callbacks of the type time jump go first, as the original refreshes them first
void TimeBase::refreshCallBacks() {
	Common::Array<CallBack *> list = listed();
	for (uint i = 0; i < list.size(); i++) {
		if ((list[i]->_type & 0x0FFF) == kCallBackAtTimeJump && list[i]->wantsTime())
			list[i]->timeChanged();
	}

	list = listed();
	for (uint i = 0; i < list.size(); i++) {
		if ((list[i]->_type & 0x0FFF) != kCallBackAtTimeJump && list[i]->wantsTime())
			list[i]->timeChanged();
	}
}

void TimeBase::refreshHierarchyCallBacks() {
	refreshCallBacks();

	const Common::Array<TimeBase *> children = _children;
	for (uint i = 0; i < children.size(); i++)
		children[i]->refreshHierarchyCallBacks();
}

void TimeBase::refreshHierarchyAndDispatch() {
	adjustUpdateDepth(1);
	refreshHierarchyCallBacks();
	adjustUpdateDepth(-1);
	_set.dispatchPending(1);
}

// A master that changes takes the armed callbacks off the clock; they are armed again once it is in
// place
void TimeBase::detachCallBacks() {
	for (uint i = 0; i < _callbacks.size(); i++) {
		CallBack *callback = _callbacks[i];
		if (callback->_armed) {
			callback->cancel();
			callback->_rearm = true;
		}
	}
}

void TimeBase::detachHierarchyCallBacks() {
	detachCallBacks();

	const Common::Array<TimeBase *> children = _children;
	for (uint i = 0; i < children.size(); i++)
		children[i]->detachHierarchyCallBacks();
}

void TimeBase::reattachCallBacks() {
	if (!clockOwner())
		return;

	for (uint i = 0; i < _callbacks.size(); i++) {
		CallBack *callback = _callbacks[i];
		if (callback->_rearm) {
			callback->_rearm = false;
			callback->callMeWhen(callback->_proc, callback->_refCon, callback->_trigger, callback->_value, callback->_scale);
		}
	}
}

void TimeBase::reattachHierarchyCallBacks() {
	reattachCallBacks();

	const Common::Array<TimeBase *> children = _children;
	for (uint i = 0; i < children.size(); i++)
		children[i]->reattachHierarchyCallBacks();
}

// The timed callbacks that have come due at the clock of now. How late each one is (microseconds of
// the clock) says in which order their timers went off.
void TimeBase::collectDue(Common::Array<Due> &due) {
	bool timed = false;
	for (uint i = 0; i < _callbacks.size(); i++)
		timed = timed || _callbacks[i]->_timer;

	int64 now = 0;
	if (!timed || !readRootClock(now))
		return;

	for (uint i = 0; i < _callbacks.size(); i++) {
		CallBack *callback = _callbacks[i];
		if (!callback->isDue(now))
			continue;

		Due entry;
		entry.callback = callback;
		entry.order = callback->_order;
		entry.lateness = wrapSub(now, callback->_wake);
		due.push_back(entry);
	}
}

void TimeBase::poll() {
	_set.runTimers(this);
}

// DisposeTimeBase: the time bases that follow this one are left without a master, the callbacks go,
// and in 4.1.2 the ones that wait for this moment run first
void TimeBase::dispose() {
	while (!_children.empty())
		_children[0]->detachFromMaster();

	if (_set.version() >= kVersion4_12) {
		uint i = 0;
		while (i < _callbacks.size()) {
			CallBack *callback = _callbacks[i];
			if (callback->_noClockPart && callback->_armed) {
				_set._busy++;
				callback->runAtDispose();
				_set._busy--;
				i = 0;
			} else {
				i++;
			}
		}
	}

	while (!_callbacks.empty())
		disposeCallBack(_callbacks[0]);

	if (_clock)
		releaseClock();
	else if (_master)
		detachFromMaster();

	if (_set.version() < kVersion5_02)
		return;

	if (_offsetCallBack) {
		_offsetCallBack->timeBase().disposeCallBack(_offsetCallBack);
		_offsetCallBack = nullptr;
	}

	if (!_offsets.empty()) {
		for (uint i = 0; i < _offsets.size(); i++) {
			_offsets[i]->_offsetMaster = nullptr;
			_offsets[i]->_latency = nullptr;
			_offsets[i]->_offsetCallBack = nullptr;
			_offsets[i]->_deferredRatePending = false;
		}

		_offsets.clear();
		TimeBase *latency = _latency;
		_latency = nullptr;
		_set.dispose(latency);
	} else if (_offsetMaster) {
		removeFromOffsetMaster();
	}
}

// The offset time bases of 5.02

void TimeBase::removeFromOffsetMaster() {
	if (!_offsetMaster)
		return;

	for (uint i = 0; i < _offsetMaster->_offsets.size(); i++) {
		if (_offsetMaster->_offsets[i] == this) {
			_offsetMaster->_offsets.remove_at(i);
			break;
		}
	}

	_offsetMaster = nullptr;
}

ComponentResult TimeBase::setOffsetTimeBase(TimeBase *master, const TimeRecord &offset) {
	if (_set.version() < kVersion5_02)
		return kParamErr;

	_offsetValue = offset.value;
	_offsetScale = offset.scale;

	if (master) {
		_offsetMaster = master;
		if (!master->_latency) {
			// The latency time base runs on its own clock at +1 or -1 and tells when the offsets
			// are over
			TimeBase *latency = _set.create();
			if (!latency)
				return kMemFullErr;

			TimeRecord now;
			master->getTime(0, &now);
			now.base = nullptr;
			latency->setTime(now);
			master->_latency = latency;
		}

		_latency = master->_latency;
		if (!master->_offsetCallBack)
			master->_offsetCallBack = _latency->newCallBack(kDeferredRateType);

		_offsetCallBack = _latency->newCallBack(kDeferredRateType);
		master->_offsets.insert_at(0, this);

		TimeRecord masterTime;
		master->getTime(0, &masterTime);
		masterTime.base = nullptr;
		setTime(masterTime);
		master->getStartTime(0, &masterTime);
		masterTime.base = nullptr;
		setStartTime(masterTime);
	}

	if (!_offsetMaster)
		return kNoErr;

	// The stop time of the master, moved by the offset when it goes backward
	TimeRecord stop;
	_offsetMaster->getStopTime(0, &stop);
	stop.base = nullptr;
	if (offset.value < 0)
		stop.value = wrapAdd(stop.value, convertTimeScale(wrapNeg(offset.value), offset.scale, stop.scale));

	if (stop.value >= 0)
		setStopTime(stop);

	return kNoErr;
}

TimeBase *TimeBase::smallestOffsetTimeBase() {
	TimeBase *smallest = _offsets[0];
	int64 value = smallest->_offsetValue;
	TimeScale scale = smallest->_offsetScale;
	for (uint i = 1; i < _offsets.size(); i++) {
		TimeBase *candidate = _offsets[i];
		if (convertTimeScale(value, scale, candidate->_offsetScale) > candidate->_offsetValue) {
			value = candidate->_offsetValue;
			scale = candidate->_offsetScale;
			smallest = candidate;
		}
	}

	return smallest;
}

// A time base whose offset is larger than the one of the latency time base waits for the latency
// time base to pass the difference and takes the rate then
void TimeBase::deferRate(TimeBase *latency, TimeBase *target, int64 offset, TimeScale offsetScale, Fixed rate) {
	const int64 difference = wrapSub(convertTimeScale(offset, offsetScale, latency->_offsetScale), latency->_offsetValue);
	if (difference == 0)
		return;

	TimeRecord moment;
	latency->getTime(0, &moment);
	const int64 shift = convertTimeScale(difference, latency->_offsetScale, moment.scale);
	if (rate > 0)
		moment.value = wrapAdd(moment.value, shift);
	else if (rate < 0)
		moment.value = wrapSub(moment.value, shift);

	target->_deferredRate = rate;
	target->_deferredRatePending = true;
	moment.value = convertTimeScale(moment.value, moment.scale, kDeferredRateScale);
	target->_offsetCallBack->callMeWhen(deferredRateProc, target, kTriggerTimeEither, moment.value, kDeferredRateScale);
}

void TimeBase::startOffsetTimeBases(Fixed rate) {
	TimeBase *latency = _latency;
	TimeBase *smallest = smallestOffsetTimeBase();
	if (smallest->_offsetValue > 0) {
		latency->_offsetValue = 0;
		latency->_offsetScale = _timeScale;
	} else {
		latency->_offsetValue = smallest->_offsetValue;
		latency->_offsetScale = smallest->_offsetScale;
	}

	for (uint i = 0; i < _offsets.size(); i++)
		deferRate(latency, _offsets[i], _offsets[i]->_offsetValue, _offsets[i]->_offsetScale, rate);

	deferRate(latency, this, 0, _timeScale, rate);

	if (rate > 0)
		latency->setRateNow(0x10000);
	else if (rate < 0)
		latency->setRateNow(-0x10000);

	// The ones that need no waiting start now
	for (uint i = 0; i < _offsets.size(); i++) {
		if (convertTimeScale(_offsets[i]->_offsetValue, _offsets[i]->_offsetScale, latency->_offsetScale) == latency->_offsetValue)
			_offsets[i]->setRateNow(rate);
	}

	if (convertTimeScale(0, _timeScale, latency->_offsetScale) == latency->_offsetValue)
		setRateNow(rate);
}

void TimeBase::stopOffsetTimeBases() {
	TimeRecord now;
	getTime(0, &now);
	for (uint i = 0; i < _offsets.size(); i++) {
		TimeBase *offset = _offsets[i];
		offset->_offsetCallBack->cancel();
		offset->_deferredRatePending = false;
		TimeRecord time = now;
		time.base = offset;
		offset->setTime(time);
	}

	_offsetCallBack->cancel();
	_deferredRatePending = false;
	_latency->setRateNow(0);
	TimeRecord time = now;
	time.base = _latency;
	_latency->setTime(time);
}

void TimeBase::setOffsetTimeBasesRate(Fixed rate) {
	for (uint i = 0; i < _offsets.size(); i++) {
		if (_offsets[i]->_deferredRatePending)
			_offsets[i]->_deferredRate = rate;
		else
			_offsets[i]->setRateNow(rate);
	}

	if (_deferredRatePending)
		_deferredRate = rate;
	else
		setRateNow(rate);
}

void TimeBase::deferredRateProc(CallBack *callback, void *refCon) {
	TimeBase *timeBase = static_cast<TimeBase *>(refCon);
	timeBase->setRateNow(timeBase->_deferredRate);
	timeBase->_deferredRatePending = false;
}

TimeBaseSet::TimeBaseSet(QuickTime::ComponentManager &components, Version version) : _components(components), _version(version), _timerPending(false),
		_observer(nullptr), _shared(nullptr), _rewind(0), _timerOrder(0), _busy(0) {
}

TimeBaseSet::~TimeBaseSet() {
	_pending.clear();
	for (uint i = 0; i < _timeBases.size(); i++)
		delete _timeBases[i];

	emptyGraveyard();
}

TimeBase *TimeBaseSet::create() {
	ClockSource *source = ClockSource::openDefault(_components);
	if (!source)
		return nullptr;

	TimeBase *timeBase = new TimeBase(*this, source);
	_timeBases.push_back(timeBase);
	return timeBase;
}

void TimeBaseSet::dispose(TimeBase *timeBase) {
	bool found = false;
	for (uint i = 0; i < _timeBases.size(); i++)
		found = found || _timeBases[i] == timeBase;

	if (!found)
		return;

	if (timeBase == _shared)
		_shared = nullptr;

	timeBase->dispose();

	for (uint i = 0; i < _timeBases.size(); i++) {
		if (_timeBases[i] == timeBase) {
			_timeBases.remove_at(i);
			break;
		}
	}

	if (_busy > 0)
		_deadTimeBases.push_back(timeBase);
	else
		delete timeBase;
}

TimeBase *TimeBaseSet::sharedTimeBase() {
	if (_version < kVersion5_02)
		return nullptr;

	if (!_shared) {
		TimeBase *timeBase = create();
		if (!timeBase)
			return nullptr;

		timeBase->setRate(0x10000);
		_shared = timeBase;
	}

	return _shared;
}

void TimeBaseSet::discard(CallBack *callback) {
	if (_busy > 0)
		_deadCallBacks.push_back(callback);
	else
		delete callback;
}

void TimeBaseSet::emptyGraveyard() {
	if (_busy > 0)
		return;

	for (uint i = 0; i < _deadCallBacks.size(); i++)
		delete _deadCallBacks[i];

	for (uint i = 0; i < _deadTimeBases.size(); i++)
		delete _deadTimeBases[i];

	_deadCallBacks.clear();
	_deadTimeBases.clear();
}

void TimeBaseSet::enqueue(CallBack *callback) {
	_pending.push_back(callback);
}

void TimeBaseSet::dequeue(CallBack *callback) {
	for (uint i = 0; i < _pending.size(); i++) {
		if (_pending[i] == callback) {
			_pending.remove_at(i);
			return;
		}
	}
}

void TimeBaseSet::masterChanged(TimeBase &timeBase) {
	if (_observer)
		_observer->masterChanged(timeBase);
}

// The callbacks of the class 0 go at the start of a task, the ones that the update of a time base
// held back (the interrupt class) right after it, and the deferred ones from the timer that the
// update asked for. Only the callbacks that waited when the dispatch started run in it; what its
// procedures queue goes to the next one.
void TimeBaseSet::dispatchPending(uint8 dispatchClass) {
	uint16 wanted = 0;
	if (dispatchClass & 1)
		wanted = kCallBackAtInterrupt;
	else if (dispatchClass & 2)
		wanted = kCallBackAtInterrupt | kCallBackAtDeferredTask;

	bool needsTimer = false;
	for (uint i = 0; i < _pending.size(); i++) {
		const uint16 type = _pending[i]->_type & 0xC000;
		if (type == wanted)
			_pending[i]->_dispatchDue = true;
		else if (dispatchClass == 1 && (type & kCallBackAtDeferredTask))
			needsTimer = true;
	}

	_busy++;
	for (;;) {
		CallBack *next = nullptr;
		for (uint i = 0; i < _pending.size() && !next; i++) {
			if (_pending[i]->_dispatchDue && (_pending[i]->_type & 0xC000) == wanted) {
				next = _pending[i];
				_pending.remove_at(i);
			}
		}

		if (!next)
			break;

		if (next->_armed) {
			next->_armed = false;
			next->_queued = false;
			CallBackProc proc = next->_proc;
			void *refCon = next->_refCon;
			proc(next, refCon);
		}
	}

	if (needsTimer)
		_timerPending = true;

	_busy--;
	emptyGraveyard();
}

// Timers go off in the order of their due times, whatever the time base, and in the order in which
// they were set when two are due together. A callback that a procedure arms again can be due at
// once: the search starts over after every timer.
void TimeBaseSet::runTimers(TimeBase *only) {
	_busy++;
	for (uint round = 0; round < kMaxTimerRounds; round++) {
		Common::Array<TimeBase::Due> due;
		if (only) {
			only->collectDue(due);
		} else {
			for (uint i = 0; i < _timeBases.size(); i++)
				_timeBases[i]->collectDue(due);
		}

		if (due.empty())
			break;

		uint best = 0;
		for (uint i = 1; i < due.size(); i++) {
			if (due[i].lateness > due[best].lateness || (due[i].lateness == due[best].lateness && due[i].order < due[best].order))
				best = i;
		}

		CallBack *callback = due[best].callback;
		callback->_timer = false;

		// A procedure that runs now sees the clock as it was when the timer would have gone off
		if (callback->isInterrupt())
			_rewind = due[best].lateness;

		callback->execute();
		_rewind = 0;
	}

	_busy--;
	emptyGraveyard();
}

void TimeBaseSet::poll() {
	_busy++;
	runTimers(nullptr);

	if (_timerPending) {
		_timerPending = false;
		dispatchPending(2);
	}

	dispatchPending(0);
	_busy--;
	emptyGraveyard();
}

} // End of namespace QuickTimeModern
