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
 * The value has 64 bits so that a clock in microseconds does not overflow in a
 * long session. The base may be 0.
 */
struct TimeRecord {
	int64 value;
	QuickTime::TimeScale scale;
	const TimeBase *base;

	TimeRecord() : value(0), scale(0), base(nullptr) {}
	TimeRecord(int64 v, QuickTime::TimeScale s, const TimeBase *b = nullptr) : value(v), scale(s), base(b) {}
};

enum TimeBaseFlags {
	kLoopTimeBase = 1,           // Time wraps from the stop time to the start time.
	kPalindromeLoopTimeBase = 2, // Time turns around at the ends: the rate changes sign.
	kMaintainTimeBaseZero = 4    // The zero of the time base does not move: setting the time does nothing.
};

/** Where the time is in relation to the start and the stop time. */
enum TimeBaseStatus {
	kTimeBaseBeforeStartTime = 1,
	kTimeBaseAfterStopTime = 2
};

/** The type of a callback: when it is evaluated. */
enum CallBackType {
	kCallBackAtTime = 1,           // The time passes the value that the callback was armed with.
	kCallBackAtRate = 2,           // The rate changes in the way the trigger says.
	kCallBackAtTimeJump = 3,       // The time is set, or the master changes.
	kCallBackAtExtremes = 4,       // The time reaches the start or the stop time.
	kCallBackAtDispose = 5,        // From 4.1.2 on: nothing fires it while its time base lives; its procedure runs when the time base goes.
	kCallBackAtDeferredTask = 0x4000,
	kCallBackAtInterrupt = 0x8000  // Runs at once when it fires; the others wait for the next dispatch.
};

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
 * Convert a time to another time scale.
 *
 * The product with the new scale is divided by the old one and cut toward
 * zero; when the new scale is the larger of the two and the division was not
 * exact, the result is one more, whatever the sign. Both ends of the range of
 * a track are converted this way, so the rule decides the sample that a time
 * maps to. The product has more than 64 bits where it must; a result that does
 * not fit in 64 bits is what the 32 bit word arithmetic of the original
 * QuickTime makes of it, which is not a clean saturation.
 *
 * @return the converted time; 0 for an old scale of 0
 */
int64 convertTimeScale(int64 value, QuickTime::TimeScale from, QuickTime::TimeScale to);

/**
 * Narrow a 64 bit time to the 32 bit TimeValue the toolbox answers.
 *
 * A value that is not in the 33 bits around zero gives 0x7FFFFFFF or
 * 0x80000000. Inside those bits the low word is kept as it is, so a value from
 * 2^31 up to 2^32 wraps to a negative number (and the same below zero).
 */
QuickTime::TimeValue clampTime(int64 value);

/**
 * Multiply a time by a 16.16 rate with a 64 bit product, cut toward zero.
 */
int64 scaleByRate(int64 value, QuickTime::Fixed rate);

/**
 * Multiply a time by a 16.16 rate and round to the nearest, half up: the
 * arithmetic of a time base. A rate of 1.0 leaves the value alone and a rate of
 * 0 gives 0.
 */
int64 mulDivTimeValue(int64 value, QuickTime::Fixed rate);

/**
 * Compute value * scale / divisor with a product of up to 96 bits, rounded
 * to the nearest with halves going up in magnitude, the sign taken from the
 * three operands. A divisor of 0 gives the largest time.
 */
int64 wideScale(int64 value, int32 scale, int32 divisor);

/**
 * The procedure of a callback. The callback is disarmed before the procedure
 * runs, so that the procedure can arm it again.
 */
typedef void (*CallBackProc)(CallBack *callback, void *refCon);

/**
 * A request to be called when something happens to a time base.
 *
 * It belongs to its time base, which evaluates it. A clock of QuickTime can call
 * back from a timer; here nothing runs by itself: the callbacks of every time
 * base are evaluated by TimeBaseSet::poll(), which Runtime::task() calls, and by
 * the calls that change a time base (setRate, setTime, the range) at once.
 *
 * When a callback fires (its time came, its rate test holds, the time was
 * set...) it is executed: one of the type kCallBackAtInterrupt runs its
 * procedure then, unless the time base is being updated; every other one
 * waits in the queue of the set and runs at the next dispatch, which is the
 * start of the next task. A callback fires once per arming. The timed ones
 * (kCallBackAtTime and kCallBackAtExtremes) that come due together fire in
 * the order of their due times, the others in the order in which the time
 * base created them (the callbacks of kCallBackAtTimeJump first, as the
 * original refreshes them first).
 */
class CallBack {
public:
	uint16 type() const { return _type; }

	TimeBase &timeBase() const { return *_timeBase; }

	/**
	 * Arm the callback.
	 *
	 * @param refCon    Given back to the procedure.
	 * @param trigger   A CallBackTrigger: for kCallBackAtTime the direction in
	 *                  which the time may pass the value, for kCallBackAtRate
	 *                  the comparison of the new rate with the value, for
	 *                  kCallBackAtExtremes kTriggerAtStart or kTriggerAtStop.
	 * @param value     The time for kCallBackAtTime, or the 16.16 rate to compare
	 *                  with.
	 * @param scale     The time scale of the value; 0 for the one of the time
	 *                  base.
	 * @return kNoErr, or kParamErr when it is armed already or has no procedure
	 */
	QuickTime::ComponentResult callMeWhen(CallBackProc proc, void *refCon, int32 trigger, int64 value, QuickTime::TimeScale scale);

	/** Disarm it. */
	void cancel();

	/** Whether it was armed and has not fired or been cancelled. */
	bool isArmed() const { return _armed; }

private:
	friend class TimeBase;
	friend class TimeBaseSet;

	CallBack(TimeBase &timeBase, uint16 type);

	uint16 baseType() const { return _type & 0x3FFF; }
	bool isInterrupt() const { return (_type & kCallBackAtInterrupt) != 0; }
	bool wantsRate() const;
	bool wantsTime() const;

	// The part of a callback that a clock plays
	void clockArm(int32 trigger, int64 value, QuickTime::TimeScale scale);
	void clockCancel();
	void schedule();
	void refreshBounds(bool start, bool stop);
	void rateChanged();
	void timeChanged();
	void boundsChanged(bool start, bool stop);
	void evaluateRate();

	/** Whether the timer has gone off by a time of the clock (microseconds). */
	bool isDue(int64 now) const;

	/**
	 * The delay, in microseconds, that the clock gives the timer: how long the
	 * time base takes to get from its time to the target.
	 */
	int64 timerDelay(int64 current, QuickTime::Fixed rate) const;

	/** Run the callback: at once or through the queue of the set. */
	void execute();

	/**
	 * Run the procedure of a callback that waits for the disposal of its time
	 * base.
	 */
	void runAtDispose();

	TimeBase *_timeBase;
	uint16 _type;
	bool _armed;          // It was armed and has not fired.
	bool _queued;         // It fired and waits in the queue of the set.
	bool _dispatchDue;    // The dispatch that is running will call it.
	bool _listed;         // The time base tells it about its changes.
	bool _rearm;          // It was armed when the master changed: arm it again.
	bool _noClockPart;    // 4.1.2: kCallBackAtDispose never fires by itself.
	bool _clockArmed;     // The part of the clock is armed.
	bool _timer;          // The timer of the clock is set.
	uint32 _order;        // When the timer was set, counted over all the callbacks of the set.
	int64 _wake;          // The time of the clock, in microseconds, at which the timer goes off.
	CallBackProc _proc;
	void *_refCon;
	int32 _trigger;
	int64 _value;
	QuickTime::TimeScale _scale;
	int64 _target;        // Time base scale.
	QuickTime::Fixed _targetRate;
	uint16 _bound;        // The trigger of a callback at the extremes.
	int64 _startTime;     // The start time at the last notification.
	int64 _stopTime;
};

/**
 * Told when the master of a time base changes (4.1.2 and later): the movies
 * whose time base is the one that changed, or follows it, tell the handlers of
 * their tracks that their time base is another.
 */
class TimeBaseObserver {
public:
	virtual ~TimeBaseObserver() {}

	/** The time base follows another clock or another time base. */
	virtual void masterChanged(TimeBase &timeBase) = 0;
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
	 * Follow another clock.
	 *
	 * The current time is kept: the anchor is recomputed. The callbacks that
	 * were armed are armed again on the new clock. 3.0 then tells every callback
	 * that the start, the stop, the time and the rate changed; later releases
	 * tell the observer of the set instead.
	 *
	 * @param source     The new clock, taken over; 0 for the default clock.
	 * @param slaveZero  The time of this time base at which the master time is
	 *                   zero, or 0 to keep the current time.
	 */
	void setMasterClock(ClockSource *source, const TimeRecord *slaveZero);

	/**
	 * Follow another time base.
	 *
	 * A chain deeper than ten, and a loop, are refused without a change.
	 */
	void setMasterTimeBase(TimeBase *master, const TimeRecord *slaveZero);

	/** The time base this one follows, 0 when it follows a clock. */
	TimeBase *masterTimeBase() const { return _master; }

	/** The time scale of the time base: the one of its master. */
	QuickTime::TimeScale timeScale() const { return _timeScale; }

	/**
	 * The time now.
	 *
	 * @param scale   The scale of the answer; 0 for the scale of the time base.
	 * @param record  Receives the time with its scale and base, when not 0.
	 * @return the time, saturated to 32 bits
	 */
	QuickTime::TimeValue getTime(QuickTime::TimeScale scale, TimeRecord *record = nullptr);

	/** The same with the 64 bits of the value. */
	int64 getTime64(QuickTime::TimeScale scale);

	/**
	 * Set the time: a time that is relative to another
	 * time base is converted to this one (convertTime), then to the scale of
	 * this time base, and the anchor moves. The callbacks of the type
	 * kCallBackAtTimeJump fire. A time base with the flag
	 * kMaintainTimeBaseZero ignores the call.
	 */
	void setTime(const TimeRecord &time);

	/** Set the time given as a value and a scale. */
	void setValue(QuickTime::TimeValue value, QuickTime::TimeScale scale);

	/**
	 * Convert a time to the time and the scale of this time base.
	 *
	 * A time with no base is relative to this one. A time relative to another
	 * time base is moved along the chain of masters to the first ancestor the
	 * two have in common; when they have none, through the times they are at
	 * now.
	 */
	void convertTime(TimeRecord &time);

	/**
	 * The rate of this time base alone, 16.16. In 5.02 a rate that waits for the
	 * output latency (the deferred rate) is answered as if it were set.
	 */
	QuickTime::Fixed rate() const { return _deferredRatePending ? _deferredRate : _rate; }

	/**
	 * The rate of this time base times the rates of its masters and of the
	 * clock.
	 */
	QuickTime::Fixed effectiveRate() const;

	/**
	 * Set the rate: the time is read first so that it does
	 * not jump, the anchor is recomputed, and the callbacks of the type
	 * kCallBackAtRate fire on this time base and on the ones that follow it.
	 *
	 * In 5.02 a time base that has offset time bases starts them one
	 * after the other: the ones whose offset is larger wait for the latency
	 * time base and take the rate later.
	 */
	void setRate(QuickTime::Fixed rate);

	QuickTime::TimeValue getStartTime(QuickTime::TimeScale scale, TimeRecord *record = nullptr) const;

	QuickTime::TimeValue getStopTime(QuickTime::TimeScale scale, TimeRecord *record = nullptr) const;

	/**
	 * Set the start time. A time that is before it moves
	 * to it.
	 */
	void setStartTime(const TimeRecord &time);

	/**
	 * Set the stop time. A time that is after it moves
	 * to it.
	 */
	void setStopTime(const TimeRecord &time);

	/** The flags, a TimeBaseFlags set. */
	uint16 flags() const { return _flags; }

	void setFlags(uint16 flags);

	/**
	 * Tell whether the time is out of its range.
	 *
	 * @param unpinned  Receives the time that the clock gives, before the range
	 *                  cuts it, when not 0.
	 * @return 0, kTimeBaseBeforeStartTime or kTimeBaseAfterStopTime
	 */
	int16 status(TimeRecord *unpinned = nullptr);

	/**
	 * Make a callback.
	 *
	 * @return the callback, which the time base owns; 0 without a clock, and 0
	 *         for a type that the clock does not know (the types 1 to 4, and 5
	 *         from 4.1.2)
	 */
	CallBack *newCallBack(uint16 type);

	void disposeCallBack(CallBack *callback);

	uint callBackCount() const { return _callbacks.size(); }

	/**
	 * Evaluate the callbacks of the time base against the time now and execute
	 * the ones that are due. TimeBaseSet::dispatchPending runs the queued ones.
	 */
	void poll();

	// QuickTime 5.0.2: offset time bases, the deferred rate and the rate
	// refcon. A release before it has none of them.

	/**
	 * Make this time base an offset time base of a master (SetOffsetTimeBase):
	 * a time base that runs the offset ahead of (a negative offset) or behind the
	 * time of the master, which the media handlers use to decode and to play
	 * with their latency. It takes the time, the start and the rate of the
	 * master, the others after the difference of the offsets has passed on the
	 * latency time base that the master makes for them.
	 *
	 * @param master  The master; 0 changes the offset only.
	 * @param offset  The offset, with its time scale.
	 * @return kNoErr, or kParamErr before 5.02
	 */
	QuickTime::ComponentResult setOffsetTimeBase(TimeBase *master, const TimeRecord &offset);

	/** The master that this time base is an offset time base of, 0 for none. */
	TimeBase *offsetMaster() const { return _offsetMaster; }

	/**
	 * A client value tied to the current rate; any change of the rate clears
	 * it.
	 */
	int32 rateRefCon() const { return _rateRefCon; }
	void setRateRefCon(int32 value) { _rateRefCon = value; }

	/** Whether a rate set by the master waits for its callback. */
	bool hasDeferredRate() const { return _deferredRatePending; }

private:
	friend class CallBack;
	friend class TimeBaseSet;

	struct Reading {
		int64 value;
		QuickTime::TimeScale scale;
		Reading() : value(0), scale(0) {}
	};

	struct ChainEnd {
		uint depth;
		QuickTime::ComponentID clockId;
		ChainEnd() : depth(0), clockId(0) {}
	};

	struct Evaluation {
		int64 masterValue;
		QuickTime::TimeScale scale;
		int64 raw;        // What the anchors give, before the range and the loop.
		int64 unpinned;   // What the status call hands out.
		int64 current;    // The time of the time base.
		int16 status;
		bool folded;      // The loop moved the time: the anchors have to follow.
		bool reflected;   // The palindrome turned the time around.
		Evaluation() : masterValue(0), scale(0), raw(0), unpinned(0), current(0), status(0), folded(false), reflected(false) {}
	};

	bool readClock(QuickTime::ClockTime &time) const;
	int64 readTime();
	bool readRootClock(int64 &microseconds) const;
	bool readMaster(Reading &reading, bool unpinned);
	bool evaluate(Evaluation &evaluation, bool unpinned);
	void applyFold(const Evaluation &evaluation);
	int16 refresh(TimeRecord *unpinned);
	void anchorAt(int64 masterValue, int64 current);
	void setAnchor(int64 current);
	QuickTime::TimeValue buildRecord(int64 value, QuickTime::TimeScale scale, TimeRecord *record) const;
	void rebase(const TimeRecord *slaveZero);
	const TimeBase *clockOwner() const;
	ChainEnd chainEnd() const;
	void accumulateChain(uint depth, QuickTime::Fixed &rate, int64 &offset) const;
	void detachFromMaster();
	void releaseClock();
	void addChild(TimeBase *child);
	void adjustUpdateDepth(int delta);
	Common::Array<CallBack *> listed() const;

	// Notifications to this time base and to the ones that follow it
	void notifyRateChanged();
	void notifyBoundsChanged(bool start, bool stop);
	void notifyCallBacksRate();
	void notifyCallBacksBounds(bool start, bool stop);
	void refreshCallBacks();
	void refreshHierarchyCallBacks();
	void refreshHierarchyAndDispatch();
	void detachCallBacks();
	void detachHierarchyCallBacks();
	void reattachCallBacks();
	void reattachHierarchyCallBacks();
	void masterChanged();

	// Offset time bases and the deferred rate
	void setRateNow(QuickTime::Fixed rate);
	void startOffsetTimeBases(QuickTime::Fixed rate);
	void stopOffsetTimeBases();
	void setOffsetTimeBasesRate(QuickTime::Fixed rate);
	TimeBase *smallestOffsetTimeBase();
	void removeFromOffsetMaster();
	void deferRate(TimeBase *latency, TimeBase *target, int64 difference, QuickTime::TimeScale differenceScale, QuickTime::Fixed rate);
	static void deferredRateProc(CallBack *callback, void *refCon);

	/** The work of disposing of the time base, before the object goes. */
	void dispose();

	// A timed callback that has come due: how late it is (microseconds of the clock) and in which
	// order the timers were set
	struct Due {
		CallBack *callback;
		int64 lateness;
		uint32 order;
		Due() : callback(nullptr), lateness(0), order(0) {}
	};

	void collectDue(Common::Array<Due> &due);

	TimeBaseSet &_set;
	Common::ScopedPtr<ClockSource> _clock;
	TimeBase *_master;
	Common::Array<TimeBase *> _children;
	QuickTime::TimeScale _timeScale;
	QuickTime::Fixed _rate;
	int64 _masterAnchor;   // The master time at the last anchor.
	int64 _localAnchor;    // Added to the scaled master time.
	int64 _value;          // The time at the last evaluation.
	int64 _startTime;
	int64 _stopTime;
	uint16 _flags;
	int _updateDepth;
	int _foldDepth;        // How many turns of a loop are being made inside one another.
	bool _foldLimit;       // The turns went too deep: no more are made until the outermost one is done.
	bool _cacheValid;      // A time base that stands still (rate 0) answers from what it found at the first reading.
	int64 _cacheRoot;      // That time, in the scale of the time base.
	Common::Array<CallBack *> _callbacks;
	int32 _rateRefCon;
	int64 _offsetValue;
	QuickTime::TimeScale _offsetScale;
	QuickTime::Fixed _deferredRate;
	bool _deferredRatePending;
	TimeBase *_offsetMaster;
	TimeBase *_latency;
	Common::Array<TimeBase *> _offsets;
	CallBack *_offsetCallBack;
};

/**
 * The time bases of a runtime.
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
	 * Make a time base on the default clock.
	 *
	 * @return the time base, owned by the set; 0 when there is no clock
	 */
	TimeBase *create();

	/** Dispose of a time base and of its callbacks. */
	void dispose(TimeBase *timeBase);

	/**
	 * The time base that every client of the runtime can share, made at the
	 * first request with the rate 1.0 (5.02, GetSharedTimeBase).
	 *
	 * @return the time base, 0 before 5.02 or without a clock
	 */
	TimeBase *sharedTimeBase();

	/**
	 * Run the callbacks that are due, of the class of the call.
	 *
	 * @param dispatchClass  0 at the start of a task: everything that is due;
	 *                       1 after a call that changed a time base: only the
	 *                       callbacks of the interrupt and deferred classes;
	 *                       2 after a timer: the deferred ones.
	 */
	void dispatchPending(uint8 dispatchClass);

	/**
	 * Poll every time base and then dispatch what is due (class 0). The dispatch
	 * of the class 2 that a callback asked for goes first.
	 */
	void poll();

	/** Tell this observer when a master changes; 0 for none. */
	void setObserver(TimeBaseObserver *observer) { _observer = observer; }

	/** The number of callbacks that wait for the next dispatch. */
	uint pendingCount() const { return _pending.size(); }

	/** The time bases, in the order in which they were made. */
	uint count() const { return _timeBases.size(); }
	TimeBase *at(uint index) const { return _timeBases[index]; }

private:
	friend class CallBack;
	friend class TimeBase;

	void enqueue(CallBack *callback);
	void dequeue(CallBack *callback);
	void masterChanged(TimeBase &timeBase);

	/**
	 * Delete a callback now, or when the dispatch or the poll that may hold it
	 * is over.
	 */
	void discard(CallBack *callback);
	void emptyGraveyard();

	/**
	 * Fire the timed callbacks that are due, one at a time, the one that is the latest first
	 * (timers go off in the order of their due times): a callback that its procedure arms again may
	 * be due in the same poll.
	 *
	 * @param only  The time base to look at, 0 for all of them.
	 */
	void runTimers(TimeBase *only);

	/** The clocks read this much earlier than the host says (microseconds). */
	int64 rewind() const { return _rewind; }

	/** The number that a timer takes when it is set. */
	uint32 nextTimerOrder() { return _timerOrder++; }

	QuickTime::ComponentManager &_components;
	QuickTime::Version _version;
	Common::Array<TimeBase *> _timeBases;
	Common::Array<CallBack *> _pending;  // The callbacks that fired, in the order of firing.
	Common::Array<CallBack *> _deadCallBacks;
	Common::Array<TimeBase *> _deadTimeBases;
	bool _timerPending;
	TimeBaseObserver *_observer;
	TimeBase *_shared;
	int64 _rewind;
	uint32 _timerOrder;
	int _busy;                           // How many dispatches and polls run: nothing is deleted meanwhile.
};

} // End of namespace QuickTimeModern

#endif
