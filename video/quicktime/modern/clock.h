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

#ifndef VIDEO_QUICKTIME_MODERN_CLOCK_H
#define VIDEO_QUICKTIME_MODERN_CLOCK_H

#include "common/mutex.h"

#include "video/quicktime/component.h"
#include "video/quicktime/component/typed_components.h"
#include "video/quicktime/runtime.h"

namespace QuickTimeModern {

/**
 * The time scale of the system clock and of the sound clock: microseconds.
 */
static const QuickTime::TimeScale kClockTimeScale = 1000000;

/**
 * The subtype of the system clock, 'micr': the host clock in microseconds.
 */
static const QuickTime::OSType kClockMicroseconds = MKTAG('m', 'i', 'c', 'r');

/**
 * The subtype of the clock that follows the progress of the sound output.
 */
static const QuickTime::OSType kClockSound = MKTAG('s', 'o', 'u', 'n');

/**
 * Selectors of the sound clock beyond the ones of a clock component.
 */
enum SoundClockSelector {
	kSoundClockRecordOutputProgress = 0x0400, // params: SoundClockProgress *
	kSoundClockReset = 0x0401                 // no params
};

/**
 * The parameter block of kSoundClockRecordOutputProgress.
 */
struct SoundClockProgress {
	uint32 frames;         // The frames the output consumed since the last report.
	QuickTime::Fixed rate; // The frame rate of the output, 16.16 Hz.

	SoundClockProgress() : frames(0), rate(0) {}
};

/**
 * The system clock, the component {'clok', 'micr', 'appl'} that every time base
 * is bound to unless a movie takes the clock of its sound.
 *
 * It reads QuickTime::Clock of the options, the milliseconds of the host, and
 * answers microseconds: its callbacks are not implemented because the time
 * bases poll (see TimeBase). Inside Runtime::task() the reading is held, so
 * that every reader of the call sees the same instant (decoding takes no
 * time); with Options::dropLateFrames it is not held. The 32 bit reading of
 * the host is unwrapped into a 64 bit counter.
 * The component answers rate 1.0 and kClockRateIsLinear.
 */
class SystemClockComponent : public QuickTime::ClockComponent {
public:
	explicit SystemClockComponent(QuickTime::Clock &host);
	~SystemClockComponent() override;

	/**
	 * Read the clock.
	 *
	 * @return the microseconds since the first reading, never going back
	 */
	int64 microseconds();

	/**
	 * Read the clock of the host now, whatever is held: what the audio thread
	 * needs to say when it pulled its frames. The origin is the one of
	 * microseconds().
	 */
	int64 liveMicroseconds();

	/**
	 * Freeze the reading until release(): the host time of a task.
	 *
	 * @param millis  The reading of the host clock to answer.
	 */
	void hold(uint32 millis);

	/** Let the reading follow the host again. */
	void release();

	QuickTime::ComponentResult getTime(QuickTime::ComponentInstance *instance, QuickTime::ClockTime &time) override;

private:
	int64 reading(uint32 millis);

	QuickTime::Clock &_host;
	Common::Mutex *_lock;   // 0 where there is no system: the tests of the pure parts.
	int64 _total;           // The last reading of the host, unwrapped to 64 bits (milliseconds).
	uint32 _firstMillis;
	bool _started;
	bool _held;
	uint32 _heldMillis;
};

/**
 * The sound clock, the component {'clok', 'soun', 'appl'} (flags
 * kClockRateIsLinear | kClockCanHandleIntermittentSound).
 *
 * It is the system clock corrected by what the sound output really consumed:
 * the mixer reports the frames it pulled (recordOutputProgress) and the clock
 * keeps a ring of the last reports, compares the audio time they cover with
 * the host time they took and moves its anchor toward the audio, so that the
 * time of a movie that has sound follows the sound card and not the host
 * clock. It never goes back: a reading is at least one tick past the last one.
 * Without a report (no sound pulled, or a manual clock) it is the system
 * clock. recordOutputProgress is called on the audio thread; the other calls
 * come from the thread of the host, so the anchors need a lock.
 */
class SoundClockComponent : public QuickTime::ClockComponent {
public:
	explicit SoundClockComponent(SystemClockComponent &system);
	~SoundClockComponent() override;

	/**
	 * The output consumed frames.
	 *
	 * The reports that add up to about a second of sound make one entry of the
	 * ring of fifty; each entry knows how much sound it covers and how much
	 * host time it took, and the difference, averaged over the ring, is the
	 * correction that the clock works toward during the next second. The first
	 * report after a reset only anchors the clock.
	 *
	 * @param frames  Frames pulled by the mixer since the last report; 0 asks
	 *                for a first anchor.
	 * @param rate    Frame rate of the output, 16.16 Hz.
	 */
	void recordOutputProgress(uint32 frames, QuickTime::Fixed rate);

	/**
	 * Forget the history of the reports: the next report starts a new ring and
	 * applies at once what was still to be corrected. The time of the clock does
	 * not jump.
	 */
	void reset();

	QuickTime::ComponentResult getTime(QuickTime::ComponentInstance *instance, QuickTime::ClockTime &time) override;
	bool canDo(int16 selector) const override;
	QuickTime::ComponentResult dispatch(QuickTime::ComponentInstance *instance, int16 selector, void *params) override;

private:
	// What the output reported for a stretch of about a second
	struct Progress {
		int64 hostTime;     // The host time at which the entry was opened.
		uint32 elapsedHost; // The host time that it really took.
		uint32 duration;    // The sound that it covers.

		Progress() : hostTime(0), elapsedHost(0), duration(0) {}
	};

	static const uint kProgressCount = 50;

	uint32 progressDuration(uint32 frames, QuickTime::Fixed rate);
	void applyCorrection(int64 host, int32 correction);
	void startHistory(int64 host);
	void convergeCorrection(int64 host);
	void advanceRing(int64 host);

	SystemClockComponent &_system;
	Common::Mutex *_lock;           // 0 where there is no system: the tests of the pure parts.
	int64 _anchorHost;              // The host time at the last anchor.
	int64 _anchorClock;             // The time of the clock at the last anchor.
	int64 _lastReturned;
	int64 _correctionHost;          // The host time at which the correction was requested.
	int32 _requested;               // The correction to make, microseconds.
	int32 _applied;                 // The part of it that the anchor has moved by already.
	Progress _ring[kProgressCount];
	uint _write;
	uint _oldest;
	bool _resetPending;
	bool _firstPending;
	uint32 _quantum;                // The sound that makes an entry, microseconds.
	QuickTime::Fixed _cachedRate;
	uint32 _cachedFrames;
	uint32 _cachedDuration;
};

/**
 * The two clock components of a runtime. The component manager owns them.
 */
struct RuntimeClocks {
	SystemClockComponent *systemClock;
	SoundClockComponent *soundClock;

	RuntimeClocks() : systemClock(nullptr), soundClock(nullptr) {}
};

/**
 * Register the clocks of a runtime: the system clock {'clok', 'micr'} reading
 * the clock of the host and the sound clock {'clok', 'soun'} on top of it.
 *
 * @param manager  The manager; it owns the components.
 * @param host     The clock of the host that the system clock reads; it must
 *                 outlive the manager.
 */
RuntimeClocks registerClocks(QuickTime::ComponentManager &manager, QuickTime::Clock &host);

/**
 * A clock instance as a time base uses it: opened from the component manager,
 * read through the typed protocol of the clock components and closed with the
 * time base.
 */
class ClockSource {
public:
	/**
	 * Take an instance that is open.
	 *
	 * @param manager   The manager that opened it; it must outlive the source.
	 * @param instance  The instance; the source closes it.
	 */
	ClockSource(QuickTime::ComponentManager &manager, QuickTime::ComponentInstance *instance);
	~ClockSource();

	/**
	 * Open the clock a new time base gets: {'clok', 'micr', 'appl'} that is
	 * rate linear, else the {'clok', 'tick'} clock.
	 *
	 * @return the source, or 0 when no clock is registered
	 */
	static ClockSource *openDefault(QuickTime::ComponentManager &manager);

	QuickTime::ComponentInstance *instance() const { return _instance; }
	QuickTime::ComponentManager &manager() const { return _manager; }

	/**
	 * Read the clock.
	 *
	 * @return false when the component refuses to answer
	 */
	bool read(QuickTime::ClockTime &time) const;

	/** The rate of the clock, 16.16; 1.0 when it does not say. */
	QuickTime::Fixed rate() const;

	/**
	 * Tell the clock which time base follows it; 0 when none does any more.
	 */
	void attach(void *timeBase) const;

private:
	QuickTime::ComponentManager &_manager;
	QuickTime::ComponentInstance *_instance;
};

} // End of namespace QuickTimeModern

#endif
