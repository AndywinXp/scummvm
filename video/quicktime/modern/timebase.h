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

#ifndef VIDEO_QUICKTIME_MODERN_TIMEBASE_H
#define VIDEO_QUICKTIME_MODERN_TIMEBASE_H

#include "common/array.h"
#include "common/ptr.h"

#include "video/quicktime/modern/capabilities.h"
#include "video/quicktime/modern/clock.h"

namespace QuickTimeModern {

class CallBack;
class TimeBase;
class TimeBaseSet;

/**
 * A time with its scale and the time base it is relative to.
 *
 * The value has 64 bits (the wide of the original) so that a clock in
 * microseconds does not overflow in a long session. The base may be 0.
 */
struct TimeRecord {
	int64 value;
	QuickTime::TimeScale scale;
	const TimeBase *base;

	TimeRecord() : value(0), scale(0), base(nullptr) {}
	TimeRecord(int64 v, QuickTime::TimeScale s, const TimeBase *b = nullptr) : value(v), scale(s), base(b) {}
};

/** The flags of a time base (SetTimeBaseFlags). */
enum TimeBaseFlags {
	kLoopTimeBase = 1,           // Time wraps from the stop time to the start time.
	kPalindromeLoopTimeBase = 2, // Time turns around at the ends: the rate changes sign.
	kMaintainTimeBaseZero = 4    // The zero of the time base does not move: setting the time does nothing.
};

/** What GetTimeBaseStatus answers. */
enum TimeBaseStatus {
	kTimeBaseBeforeStartTime = 1,
	kTimeBaseAfterStopTime = 2
};

/** The type of a callback: when it is evaluated. */
enum CallBackType {
	kCallBackAtTime = 1,           // The time passes the value of CallMeWhen.
	kCallBackAtRate = 2,           // The rate changes in the way the trigger says.
	kCallBackAtTimeJump = 3,       // The time is set, or the master changes.
	kCallBackAtExtremes = 4,       // The time reaches the start or the stop time.
	kCallBackAtDeferredTask = 0x4000,
	kCallBackAtInterrupt = 0x8000  // Not distinguished here: nothing runs at interrupt time.
};

/** The trigger flags of CallMeWhen. */
enum CallBackTrigger {
	kTriggerTimeFwd = 0x0001,
	kTriggerTimeBwd = 0x0002,
	kTriggerTimeEither = 0x0003,
	kTriggerRateLT = 0x0004,
	kTriggerRateGT = 0x0008,
	kTriggerRateEqual = 0x0010,
	kTriggerRateLTE = 0x0014,
	kTriggerRateGTE = 0x0018,
	kTriggerRateNotEqual = 0x001C,
	kTriggerRateChange = 0,
	kTriggerAtStart = 0x0001,
	kTriggerAtStop = 0x0002
};

/**
 * Convert a time to another time scale the way the original does.
 *
 * The product with the new scale is divided by the old one and cut toward
 * zero; when the new scale is the larger of the two and the division was not
 * exact, the result is one more. Both ends of the range of a track are
 * converted this way, so the rule decides the sample that a time maps to.
 *
 * @return the converted time; 0 for an old scale of 0
 */
int64 convertTimeScale(int64 value, QuickTime::TimeScale from, QuickTime::TimeScale to);

/**
 * Narrow a 64 bit time to the 32 bit TimeValue the toolbox answers.
 *
 * Values past the limits give 0x7FFFFFFF and 0x80000000.
 */
QuickTime::TimeValue clampTime(int64 value);

/**
 * Multiply a time by a 16.16 rate with a 64 bit product, cut toward zero
 * (MulDivTimeValue of the original with the divisor 0x10000).
 */
int64 scaleByRate(int64 value, QuickTime::Fixed rate);

/**
 * The procedure of a callback. The callback is disarmed before the procedure
 * runs, so that the procedure can arm it again.
 */
typedef void (*CallBackProc)(CallBack *callback, void *refCon);

/**
 * A request to be called when something happens to a time base.
 *
 * It belongs to its time base, which evaluates it. The original asked the
 * clock to call back from a timer; here nothing runs by itself: the callbacks
 * of every time base are evaluated by TimeBaseSet::poll(), which Runtime::task()
 * calls, and by the calls that change a time base (setRate, setTime, the
 * range) at once. A callback that is due fires once per arming, in the order
 * in which the time base created them (the callbacks of kCallBackAtTimeJump
 * first, as the original refreshes them first).
 */
class CallBack {
public:
	uint16 type() const { return _type; }

	TimeBase &timeBase() const { return *_timeBase; }

	/**
	 * Arm the callback (CallMeWhen).
	 *
	 * @param refCon    Given back to the procedure.
	 * @param trigger   A CallBackTrigger: for kCallBackAtTime the direction in
	 *                  which the time may pass the value, for kCallBackAtRate
	 *                  the comparison of the new rate with the value, for
	 *                  kCallBackAtExtremes kTriggerAtStart or kTriggerAtStop.
	 * @param value     The time for kCallBackAtTime, or the 16.16 rate to compare
	 *                  with.
	 * @param scale     The time scale of the value.
	 * @return kNoErr, or kParamErr when it is armed already or has no procedure
	 */
	QuickTime::ComponentResult callMeWhen(CallBackProc proc, void *refCon, int32 trigger, int64 value, QuickTime::TimeScale scale);

	/** Disarm it (CancelCallBack). */
	void cancel();

	/** Whether CallMeWhen was called and it has not fired or been cancelled. */
	bool isArmed() const { return _armed; }

private:
	friend class TimeBase;

	CallBack(TimeBase &timeBase, uint16 type) : _timeBase(&timeBase), _type(type), _armed(false), _proc(nullptr), _refCon(nullptr), _trigger(0), _value(0),
		_scale(0), _due(false) {}

	TimeBase *_timeBase;
	uint16 _type;
	bool _armed;
	CallBackProc _proc;
	void *_refCon;
	int32 _trigger;
	int64 _value;
	QuickTime::TimeScale _scale;
	bool _due;
};

/**
 * A time base: the time of a movie, driven by a clock or by another time base.
 *
 * The time is the master's time times the rate of this time base plus an
 * anchor, kept between a start time and a stop time, so that
 *
 *   time = clamp(masterTime * rate + localAnchor)
 *
 * and setting the time or the rate recomputes the anchor. The master is a
 * clock instance (ClockSource, the system clock by default) or another time
 * base; the effective rate is the product of the rates along the chain times
 * the rate of the clock. With a loop flag the time wraps (or reflects, with
 * the palindrome flag, which also negates the rate) instead of stopping at
 * the ends, and the status says when the time is before the start or after
 * the stop time. A time base that has no clock or master keeps its time where
 * it was set.
 *
 * Every call that changes the rate, the time or the range tells the
 * callbacks of the time base and of the time bases that follow it.
 */
class TimeBase {
public:
	/**
	 * @param set     The set that owns it.
	 * @param source  The clock to follow; the time base takes it and closes it.
	 *                0 for a time base that nobody drives.
	 */
	TimeBase(TimeBaseSet &set, ClockSource *source);
	~TimeBase();

	TimeBaseSet &set() const { return _set; }

	/**
	 * The clock it follows, 0 when the master is a time base or there is none.
	 */
	ClockSource *clockSource() const { return _clock.get(); }

	/**
	 * Follow another clock: SetTimeBaseMasterClock.
	 *
	 * The current time is kept: the anchor is recomputed.
	 *
	 * @param source     The new clock, taken over; 0 detaches.
	 * @param slaveZero  The time of this time base at which the master time is
	 *                   zero, or 0 to keep the current time.
	 */
	void setMasterClock(ClockSource *source, const TimeRecord *slaveZero);

	/**
	 * Follow another time base (SetTimeBaseMasterTimeBase).
	 *
	 * A chain deeper than ten, and a loop, are refused without a change.
	 */
	void setMasterTimeBase(TimeBase *master, const TimeRecord *slaveZero);

	/** The time base this one follows, 0 when it follows a clock. */
	TimeBase *masterTimeBase() const { return _master; }

	/** The time scale of the time base: the one of its master. */
	QuickTime::TimeScale timeScale() const { return _timeScale; }

	/**
	 * The time now (GetTimeBaseTime).
	 *
	 * @param scale   The scale of the answer; 0 for the scale of the time base.
	 * @param record  Receives the time with its scale and base, when not 0.
	 * @return the time, saturated to 32 bits
	 */
	QuickTime::TimeValue getTime(QuickTime::TimeScale scale, TimeRecord *record = nullptr);

	/** The same with the 64 bits of the value. */
	int64 getTime64(QuickTime::TimeScale scale);

	/**
	 * Set the time as SetTimeBaseTime does: the time is converted to the scale of
	 * this time base and the anchor moves. The callbacks of the type
	 * kCallBackAtTimeJump fire.
	 */
	void setTime(const TimeRecord &time);

	/** Set the time given as a value and a scale (SetTimeBaseValue). */
	void setValue(QuickTime::TimeValue value, QuickTime::TimeScale scale);

	/** The rate of this time base alone, 16.16. */
	QuickTime::Fixed rate() const { return _rate; }

	/**
	 * The rate of this time base times the rates of its masters and of the
	 * clock, as GetTimeBaseEffectiveRate answers.
	 */
	QuickTime::Fixed effectiveRate() const;

	/**
	 * Set the rate (SetTimeBaseRate): the time is read first so that it does
	 * not jump, the anchor is recomputed, and the callbacks of the type
	 * kCallBackAtRate fire on this time base and on the ones that follow it.
	 */
	void setRate(QuickTime::Fixed rate);

	/** The time that bounds the time base from below (GetTimeBaseStartTime). */
	QuickTime::TimeValue getStartTime(QuickTime::TimeScale scale, TimeRecord *record = nullptr) const;

	/** The time that bounds the time base from above (GetTimeBaseStopTime). */
	QuickTime::TimeValue getStopTime(QuickTime::TimeScale scale, TimeRecord *record = nullptr) const;

	/** Set the start time (SetTimeBaseStartTime). */
	void setStartTime(const TimeRecord &time);

	/** Set the stop time (SetTimeBaseStopTime). */
	void setStopTime(const TimeRecord &time);

	/** The flags, a TimeBaseFlags set. */
	uint16 flags() const { return _flags; }

	/** Set the flags (SetTimeBaseFlags). */
	void setFlags(uint16 flags);

	/**
	 * Tell whether the time is out of its range (GetTimeBaseStatus).
	 *
	 * @param unpinned  Receives the time that the clock gives, before the range
	 *                  cuts it, when not 0.
	 * @return 0, kTimeBaseBeforeStartTime or kTimeBaseAfterStopTime
	 */
	int16 status(TimeRecord *unpinned = nullptr);

	/**
	 * Make a callback (NewCallBack).
	 *
	 * @return the callback, which the time base owns; 0 without a clock
	 */
	CallBack *newCallBack(uint16 type);

	/** Dispose of a callback (DisposeCallBack). */
	void disposeCallBack(CallBack *callback);

	/**
	 * Evaluate the callbacks of the time base against the time now and queue
	 * the ones that are due. TimeBaseSet::dispatchPending runs them.
	 */
	void poll();

private:
	friend class CallBack;
	friend class TimeBaseSet;

	TimeBaseSet &_set;
	Common::ScopedPtr<ClockSource> _clock;
	TimeBase *_master;
	QuickTime::TimeScale _timeScale;
	QuickTime::Fixed _rate;
	int64 _masterAnchor;   // The master time at the last anchor.
	int64 _localAnchor;    // Added to the scaled master time.
	int64 _value;          // The time at the last evaluation.
	int64 _startTime;
	int64 _stopTime;
	uint16 _flags;
	Common::Array<CallBack *> _callbacks;
};

/**
 * The time bases of a runtime: what the process context of the original kept.
 *
 * It owns them, opens their clocks and runs the callbacks that are due. The
 * runtime asks it to poll at the start of every task.
 */
class TimeBaseSet {
public:
	/**
	 * @param components  The manager whose clock components new time bases use.
	 */
	TimeBaseSet(QuickTime::ComponentManager &components, QuickTime::Version version);
	~TimeBaseSet();

	QuickTime::ComponentManager &components() { return _components; }
	QuickTime::Version version() const { return _version; }

	/**
	 * Make a time base on the default clock, as NewTimeBase does.
	 *
	 * @return the time base, owned by the set; 0 when there is no clock
	 */
	TimeBase *create();

	/** Dispose of a time base and of its callbacks (DisposeTimeBase). */
	void dispose(TimeBase *timeBase);

	/**
	 * Run the callbacks that are due, of the class of the call.
	 *
	 * @param dispatchClass  0 at the start of a task: everything that is due;
	 *                       1 after a call that changed a time base: only the
	 *                       callbacks of the interrupt and deferred classes;
	 *                       2 from the timer of the original: the deferred ones.
	 */
	void dispatchPending(uint8 dispatchClass);

	/** Poll every time base and then dispatch what is due (class 0). */
	void poll();

private:
	QuickTime::ComponentManager &_components;
	QuickTime::Version _version;
	Common::Array<TimeBase *> _timeBases;
};

} // End of namespace QuickTimeModern

#endif
