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

#ifndef VIDEO_QUICKTIME_COMPONENT_TYPED_COMPONENTS_H
#define VIDEO_QUICKTIME_COMPONENT_TYPED_COMPONENTS_H

#include "common/endian.h"

#include "video/quicktime/component.h"
#include "video/quicktime/runtime.h"

namespace QuickTime {

/**
 * The typed bases for the component types besides the decompressors (which the codecs own): each
 * decodes the selector numbers of its type, calls typed virtuals and answers CanDo from what it
 * decodes. A component that wants the raw protocol derives from Component and implements dispatch
 * itself.
 */

static const OSType kDataHandlerComponentType = MKTAG('d', 'h', 'l', 'r');
static const OSType kControllerComponentType = MKTAG('p', 'l', 'a', 'y');
static const OSType kClockComponentType = MKTAG('c', 'l', 'o', 'k');

/** The selectors of 'dhlr' that the base decodes (QuickTimeComponents.h). */
enum DataHandlerSelector {
	kDataHandlerGetData = 0x0002,       // params: DataHandlerRead *
	kDataHandlerOpenForRead = 0x0008,
	kDataHandlerCloseForRead = 0x0009,
	kDataHandlerSetDataRef = 0x000A,    // params: const DataRef *
	kDataHandlerGetFileSize = 0x0012,   // params: int32 *
	kDataHandlerCanUseDataRef = 0x0013  // params: const DataRef *; answers 0 or 1
};

/** The parameter block of the GetData selector. */
struct DataHandlerRead {
	void *buffer;
	int32 offset; // from the start of the data
	int32 size;

	DataHandlerRead() : buffer(nullptr), offset(0), size(0) {}
};

/**
 * Data handler ('dhlr'): serves the bytes of a data reference. An instance is bound to a reference,
 * opened for reading, asked for the size and for ranges of bytes. A game with its own archive
 * format registers one of these; the built-in ones are backed by streams and by memory.
 */
class DataHandlerComponent : public Component {
public:
	virtual ComponentResult setDataRef(ComponentInstance *instance, const DataRef &ref) = 0;
	virtual ComponentResult openForRead(ComponentInstance *instance) = 0;
	virtual ComponentResult closeForRead(ComponentInstance *instance) = 0;
	virtual ComponentResult getFileSize(ComponentInstance *instance, int32 &size) = 0;

	/**
	 * Reads `size` bytes from `offset` into the buffer; an error when they are
	 * not all there.
	 */
	virtual ComponentResult getData(ComponentInstance *instance, void *buffer, int32 offset, int32 size) = 0;

	/**
	 * Whether the handler can serve the reference; the original asked before
	 * binding the handler to it.
	 */
	virtual bool canUseDataRef(const DataRef &ref) { return true; }

	bool canDo(int16 selector) const override;
	ComponentResult dispatch(ComponentInstance *instance, int16 selector, void *params) override;
};

/**
 * The selectors of the standard movie controller of the legacy releases, the
 * entries of its main routine.
 */
enum ControllerSelector {
	kControllerActivate = 0,
	kControllerDoAction = 1,
	kControllerDraw = 2,
	kControllerDrawBadge = 3,
	kControllerGetControllerBoundsRect = 4,
	kControllerGetControllerInfo = 5,
	kControllerGetCurrentTime = 6,
	kControllerGetMovie = 7,
	kControllerGetVisible = 8,
	kControllerIdle = 9,
	kControllerIsControllerAttached = 10,
	kControllerIsPlayerMessage = 11,
	kControllerKey = 12,
	kControllerNewAttachedController = 13,
	kControllerPositionController = 14,
	kControllerRemoveMovie = 15,
	kControllerSetActionFilter = 16,
	kControllerSetControllerAttached = 17,
	kControllerSetControllerBoundsRect = 18,
	kControllerSetMovie = 19,
	kControllerSetVisible = 20,
	kControllerNewMovieController = 21,
	kControllerMovieChanged = 22, // 2.01 and later
	kControllerClick = 23         // 2.01 and later
};

/**
 * Movie controller ('play'), the interface only: the number of selectors that the release answers
 * (a higher one is a bad selector) and the call that the implementation decodes. The standard
 * controllers and the VR controllers derive from it.
 */
class ControllerComponent : public Component {
public:
	/**
	 * `selectorCount` is the number of selectors of the standard controller of the
	 * legacy releases: 22 in 1.1, 24 in the others.
	 */
	explicit ControllerComponent(uint selectorCount) : _selectorCount(selectorCount) {}

	uint selectorCount() const { return _selectorCount; }

	bool canDo(int16 selector) const override;
	ComponentResult dispatch(ComponentInstance *instance, int16 selector, void *params) override;

protected:
	/** A selector below selectorCount(). */
	virtual ComponentResult controllerCall(ComponentInstance *instance, int16 selector, void *params) = 0;

private:
	uint _selectorCount;
};

/** The subtypes and flags of 'clok' (QuickTimeComponents.h). */
enum ClockSubType : uint32 {
	kClockTick = MKTAG('t', 'i', 'c', 'k'),         // 60ths since boot
	kClockSecond = MKTAG('s', 'e', 'c', 'o'),       // seconds since 1904
	kClockMillisecond = MKTAG('m', 'i', 'l', 'l'),  // 1000ths since boot
	kClockMicrosecond = MKTAG('m', 'i', 'c', 'r')   // 1000000ths since boot
};

enum ClockFlags {
	kClockRateIsLinear = 1,
	kClockImplementsCallBacks = 2,
	kClockCanHandleIntermittentSound = 4
};

/** The selectors of 'clok' that the base decodes. */
enum ClockSelector {
	kClockGetTime = 0x0001,           // params: ClockTime *
	kClockRateChanged = 0x0006,
	kClockTimeChanged = 0x0007,
	kClockSetTimeBase = 0x0008,       // params: the time base
	kClockStartStopChanged = 0x0009,  // params: ClockStartStop *
	kClockGetRate = 0x000A            // params: Fixed *
};

/** What ClockGetTime answers: a count of ticks of the clock's own scale. */
struct ClockTime {
	int64 value;
	TimeScale scale;

	ClockTime() : value(0), scale(1) {}
};

struct ClockStartStop {
	bool startChanged;
	bool stopChanged;

	ClockStartStop() : startChanged(false), stopChanged(false) {}
};

/**
 * Clock ('clok'): the time of a time base. The system clock and the manual clock of the tests are
 * of this type. The call back selectors (new, dispose, call me when, cancel) are not decoded: a
 * clock that implements call backs says so with kClockImplementsCallBacks and handles them in its
 * own dispatch.
 */
class ClockComponent : public Component {
public:
	virtual ComponentResult getTime(ComponentInstance *instance, ClockTime &time) = 0;
	virtual ComponentResult getRate(ComponentInstance *instance, Fixed &rate) { rate = 0x10000; return kNoErr; }
	virtual ComponentResult setTimeBase(ComponentInstance *instance, void *timeBase) { return kNoErr; }
	virtual ComponentResult rateChanged(ComponentInstance *instance) { return kNoErr; }
	virtual ComponentResult timeChanged(ComponentInstance *instance) { return kNoErr; }
	virtual ComponentResult startStopChanged(ComponentInstance *instance, bool startChanged, bool stopChanged) { return kNoErr; }

	bool canDo(int16 selector) const override;
	ComponentResult dispatch(ComponentInstance *instance, int16 selector, void *params) override;
};

} // End of namespace QuickTime

#endif
