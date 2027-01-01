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

#include "common/ptr.h"
#include "common/util.h"

#include "video/quicktime/modern/effects.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/icm.h"

namespace QuickTimeModern {

using namespace QuickTime;

ImageCodecManager::ImageCodecManager(QuickTime::ComponentManager &components, Version version, const ModernCapabilities &capabilities) :
		_components(components), _version(version), _capabilities(capabilities) {
}

ImageCodecManager::~ImageCodecManager() {
}

ComponentResult ImageCodecManager::buildCandidates(OSType format, Common::Array<CodecCandidate> &list) {
	list.clear();

	const ComponentDescription criteria(kImageCodecComponentType, format, 0);
	for (ComponentID id = _components.findNext(0, criteria); id != 0; id = _components.findNext(id, criteria)) {
		ComponentDescription description;
		ComponentInfo info;
		if (!_components.describe(id, description, info))
			continue;

		// a component that does not answer GetCodecInfo is not a codec of the format
		ComponentInstance *instance = _components.open(id);
		if (!instance)
			continue;

		CodecCandidate candidate;
		const ComponentResult answer = _components.call(instance, kImageCodecGetCodecInfo, &candidate.info);
		_components.close(instance);
		if (answer != kNoErr)
			continue;

		candidate.component = id;
		candidate.componentFlags = description.flags;
		candidate.score = candidate.info.decompressionSpeed;
		list.push_back(candidate);
	}

	return list.empty() ? (ComponentResult)kNoCodecErr : (ComponentResult)kNoErr;
}

bool ImageCodecManager::formatHasFlag(OSType format, uint32 flag) {
	Common::Array<CodecCandidate> list;
	if (buildCandidates(format, list) != kNoErr)
		return false;

	for (uint i = 0; i < list.size(); i++) {
		if (list[i].info.formatFlags & flag)
			return true;
	}

	return false;
}

bool ImageCodecManager::isEffectFormat(OSType format) {
	return formatHasFlag(format, kCodecFormatEffect);
}

ComponentResult ImageCodecManager::selectFromList(Common::Array<CodecCandidate> &list, uint32 requiredFlags, uint selectionFlags,
		const Common::Array<ComponentID> &preferred, uint &winner) {
	const bool resetRejected = (selectionFlags & kSelectResetRejected) != 0;

	// the fastest of the candidates that qualify: the lowest speed wins and the first of equal ones
	int best = -1;
	uint eligible = 0;
	for (uint i = 0; i < list.size(); i++) {
		if (resetRejected)
			list[i].rejected = false;

		if ((requiredFlags && !(requiredFlags & list[i].componentFlags)) || list[i].rejected)
			continue;

		eligible++;
		if (best < 0 || (int32)list[best].score > (int32)list[i].score)
			best = (int)i;
	}

	// the codecs that the user prefers, in their order, beat the fastest one: the first of them
	// that is a candidate is taken
	if (eligible > 1 && _capabilities.has(kCapUserPreferredCodecs)) {
		const ComponentID fastest = list[best].component;
		for (uint p = 0; p < preferred.size(); p++) {
			if (preferred[p] == fastest)
				break;

			int match = -1;
			for (uint i = 0; i < list.size() && match < 0; i++) {
				if (list[i].component == preferred[p] && !list[i].rejected && (!requiredFlags || (requiredFlags & list[i].componentFlags)))
					match = (int)i;
			}

			if (match >= 0) {
				best = match;
				break;
			}
		}
	}

	if (best < 0)
		return kNoCodecErr;

	winner = (uint)best;
	return kNoErr;
}

ComponentResult ImageCodecManager::selectCodec(OSType format, uint32 requiredFlags, CodecCandidate &candidate) {
	Common::Array<CodecCandidate> list;
	const ComponentResult built = buildCandidates(format, list);
	if (built != kNoErr)
		return built;

	uint winner = 0;
	const Common::Array<ComponentID> noPreference;
	const ComponentResult result = selectFromList(list, requiredFlags, 0, noPreference, winner);
	if (result != kNoErr)
		return result;

	candidate = list[winner];
	return kNoErr;
}

DecompressionSequence *ImageCodecManager::beginSequence(const SampleDescription &description, const IcmDestination &destination, Compositor &compositor,
		ComponentResult &error) {
	return beginSequence(description, destination, compositor, 0, error);
}

DecompressionSequence *ImageCodecManager::beginSequence(const SampleDescription &description, const IcmDestination &destination, Compositor &compositor,
		const SequenceSetup &setup, ComponentResult &error) {
	Common::ScopedPtr<DecompressionSequence> sequence(new DecompressionSequence(*this, compositor, description));
	error = sequence->start(destination, setup, 0);
	if (error != kNoErr)
		return nullptr;

	return sequence.release();
}

DecompressionSequence *ImageCodecManager::beginSequence(const SampleDescription &description, const IcmDestination &destination, Compositor &compositor,
		ComponentID codec, ComponentResult &error) {
	Common::ScopedPtr<DecompressionSequence> sequence(new DecompressionSequence(*this, compositor, description));
	error = sequence->start(destination, SequenceSetup(), codec);
	if (error != kNoErr)
		return nullptr;

	return sequence.release();
}

} // End of namespace QuickTimeModern
