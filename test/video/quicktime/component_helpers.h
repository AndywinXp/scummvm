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

#ifndef TEST_VIDEO_QUICKTIME_COMPONENT_HELPERS_H
#define TEST_VIDEO_QUICKTIME_COMPONENT_HELPERS_H

#include "common/endian.h"

#include "video/quicktime/component.h"
#include "video/quicktime/component/legacy_manager.h"
#include "video/quicktime/component/modern_manager.h"
#include "video/quicktime/component/negotiation.h"

namespace QuickTimeTestComponent {

using namespace QuickTime;

class RecordingComponent : public Component {
public:
	int opens;
	int closes;
	int registers;
	int unregisters;
	int targets;
	int dispatches;
	int selectorCount;            // CanDo answers yes for [0, selectorCount)
	ComponentResult openResult;
	ComponentResult registerResult;
	ComponentID lastRegisterId;
	ComponentInstance *lastInstance;
	ComponentInstance *lastTarget;
	int16 lastSelector;
	void *lastParams;
	int *destroyed;               // counts the destructor calls of the objects that share it

	RecordingComponent() : opens(0), closes(0), registers(0), unregisters(0), targets(0), dispatches(0), selectorCount(4),
		openResult(kNoErr), registerResult(kNoErr), lastRegisterId(0), lastInstance(nullptr), lastTarget(nullptr), lastSelector(0), lastParams(nullptr), destroyed(nullptr) {}

	~RecordingComponent() override {
		if (destroyed)
			++*destroyed;
	}

	ComponentResult open(ComponentInstance *instance) override {
		++opens;
		lastInstance = instance;
		return openResult;
	}

	void close(ComponentInstance *instance) override {
		++closes;
		lastInstance = instance;
	}

	ComponentResult onRegister(ComponentID id) override {
		++registers;
		lastRegisterId = id;
		return registerResult;
	}

	ComponentResult onUnregister(ComponentID id) override {
		++unregisters;
		return kNoErr;
	}

	ComponentResult onTarget(ComponentInstance *instance, ComponentInstance *target) override {
		++targets;
		lastTarget = target;
		return kNoErr;
	}

	bool canDo(int16 selector) const override {
		return selector >= 0 && selector < selectorCount;
	}

	ComponentResult dispatch(ComponentInstance *instance, int16 selector, void *params) override {
		++dispatches;
		lastInstance = instance;
		lastSelector = selector;
		lastParams = params;
		return selector >= 0 && selector < selectorCount ? 100 + selector : kBadComponentSelector;
	}
};

/** The 'dcmp' component the negotiation talks to: what it answers is data. */
class FakeDecompressor : public Component {
public:
	CodecInfo info;
	CodecCapabilities capabilities;
	ComponentResult infoResult;
	ComponentResult preResult;
	int busyCount;                // how many Busy answers are non-zero before the codec is idle
	int busyPolls;
	int opens;
	int closes;
	int infoCalls;
	int preCalls;
	int liveInstances;
	DecompressRequest lastRequest;

	FakeDecompressor(OutputType outputType, uint16 speed) : infoResult(kNoErr), preResult(kNoErr), busyCount(0), busyPolls(0),
		opens(0), closes(0), infoCalls(0), preCalls(0), liveInstances(0) {
		capabilities.outputType = outputType;
		info.decompressionSpeed = speed;
	}

	ComponentResult open(ComponentInstance *instance) override {
		++opens;
		++liveInstances;
		return kNoErr;
	}

	void close(ComponentInstance *instance) override {
		++closes;
		--liveInstances;
	}

	bool canDo(int16 selector) const override {
		return selector == kSelectorGetCodecInfo || selector == kSelectorPreDecompress || selector == kSelectorBusy;
	}

	ComponentResult dispatch(ComponentInstance *instance, int16 selector, void *params) override {
		switch (selector) {
		case kSelectorGetCodecInfo:
			++infoCalls;
			*static_cast<CodecInfo *>(params) = info;
			return infoResult;
		case kSelectorPreDecompress: {
			++preCalls;
			PreDecompressParams *block = static_cast<PreDecompressParams *>(params);
			lastRequest = *block->request;
			*block->capabilities = capabilities;
			return preResult;
		}
		case kSelectorBusy:
			++busyPolls;
			return busyCount-- > 0 ? 1 : kNoErr;
		default:
			return kBadComponentSelector;
		}
	}
};

inline OSType tag(const char *s) {
	return MKTAG(s[0], s[1], s[2], s[3]);
}

static const Version kTestedVersions[] = {kVersion1_1, kVersion2_01, kVersion2_12, kVersion3_0, kVersion4_12, kVersion5_02};
static const uint kTestedReleases = sizeof(kTestedVersions) / sizeof(kTestedVersions[0]);

/**
 * The choice that Runtime::create makes once: the flavour follows the engine.
 */
inline ComponentManager *createManager(Version version) {
	if (isLegacy(version))
		return new QuickTimeLegacy::ComponentManager(version);

	return new QuickTimeModern::ComponentManager(version);
}

} // End of namespace QuickTimeTestComponent

/**
 * The first line of a test body: the library and the helpers are visible there and nowhere in the
 * global scope, because the suites of all the areas are compiled together.
 */
#define QUICKTIME_COMPONENT_TEST_SCOPE using namespace QuickTime; using namespace QuickTimeTestComponent

#endif
