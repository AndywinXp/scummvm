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

#include "video/quicktime/component/typed_components.h"

namespace QuickTime {

bool DataHandlerComponent::canDo(int16 selector) const {
	switch (selector) {
	case kDataHandlerGetData:
	case kDataHandlerOpenForRead:
	case kDataHandlerCloseForRead:
	case kDataHandlerSetDataRef:
	case kDataHandlerGetFileSize:
	case kDataHandlerCanUseDataRef:
		return true;
	default:
		return false;
	}
}

ComponentResult DataHandlerComponent::dispatch(ComponentInstance *instance, int16 selector, void *params) {
	switch (selector) {
	case kDataHandlerGetData: {
		const DataHandlerRead *read = static_cast<const DataHandlerRead *>(params);
		return getData(instance, read->buffer, read->offset, read->size);
	}
	case kDataHandlerOpenForRead:
		return openForRead(instance);
	case kDataHandlerCloseForRead:
		return closeForRead(instance);
	case kDataHandlerSetDataRef:
		return setDataRef(instance, *static_cast<const DataRef *>(params));
	case kDataHandlerGetFileSize:
		return getFileSize(instance, *static_cast<int32 *>(params));
	case kDataHandlerCanUseDataRef:
		return canUseDataRef(*static_cast<const DataRef *>(params)) ? 1 : 0;
	default:
		return kBadComponentSelector;
	}
}

bool ControllerComponent::canDo(int16 selector) const {
	return selector >= 0 && (uint)selector < _selectorCount;
}

ComponentResult ControllerComponent::dispatch(ComponentInstance *instance, int16 selector, void *params) {
	if (!canDo(selector))
		return kBadComponentSelector;

	return controllerCall(instance, selector, params);
}

bool ClockComponent::canDo(int16 selector) const {
	switch (selector) {
	case kClockGetTime:
	case kClockRateChanged:
	case kClockTimeChanged:
	case kClockSetTimeBase:
	case kClockStartStopChanged:
	case kClockGetRate:
		return true;
	default:
		return false;
	}
}

ComponentResult ClockComponent::dispatch(ComponentInstance *instance, int16 selector, void *params) {
	switch (selector) {
	case kClockGetTime:
		return getTime(instance, *static_cast<ClockTime *>(params));
	case kClockRateChanged:
		return rateChanged(instance);
	case kClockTimeChanged:
		return timeChanged(instance);
	case kClockSetTimeBase:
		return setTimeBase(instance, params);
	case kClockStartStopChanged: {
		const ClockStartStop *change = static_cast<const ClockStartStop *>(params);
		return startStopChanged(instance, change->startChanged, change->stopChanged);
	}
	case kClockGetRate:
		return getRate(instance, *static_cast<Fixed *>(params));
	default:
		return kBadComponentSelector;
	}
}

} // End of namespace QuickTime
