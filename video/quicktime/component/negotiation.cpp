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

#include "video/quicktime/component/negotiation.h"

#include "common/textconsole.h"

namespace QuickTime {

namespace {

// a codec that never goes idle must not hang the host
const uint kMaxBusyPolls = 1 << 20;

struct Candidate {
	ComponentID component;
	ComponentInstance *instance;
	CodecInfo info;
	CodecCapabilities capabilities;
	int outputType;

	Candidate() : component(0), instance(nullptr), outputType(0) {}
};

uint32 effectiveSpeed(uint16 speed) {
	return speed != 0 ? speed : 0x10000u;
}

// the description lets go of the codec when it was its own
void closeCodec(ComponentManager &manager, DecompressorChoice &choice, ComponentInstance *instance) {
	manager.close(instance);
	if (choice.instance == instance) {
		choice.component = 0;
		choice.instance = nullptr;
	}
}

// the codec answers its info and its capabilities for the request; a candidate that cannot is left
// out
bool askCandidate(DecompressorProbe &probe, Version version, const DecompressorChoice &choice, const DecompressRequest &query, Candidate &candidate) {
	if (probe.getCodecInfo(candidate.instance, candidate.info) != kNoErr)
		return false;

	ComponentInstance *busyCodec = version == kVersion1_1 ? candidate.instance : choice.instance;
	for (uint polls = 0; busyCodec && probe.busy(busyCodec) != kNoErr; ++polls) {
		if (polls == kMaxBusyPolls) {
			warning("QuickTime: a decompressor never became idle");
			break;
		}
	}

	ComponentResult result = probe.preDecompress(candidate.instance, query, candidate.capabilities);
	if (result != kCodecConditionErr && result != kNoErr)
		return false;

	// no display has hardware output
	candidate.outputType = (int)candidate.capabilities.outputType;
	if (candidate.outputType == kOutputHardware)
		candidate.outputType = kOutputBitmap;

	return true;
}

} // End of anonymous namespace

ComponentResult SelectorProbe::getCodecInfo(ComponentInstance *instance, CodecInfo &info) {
	return callGetCodecInfo(_manager, instance, info);
}

ComponentResult SelectorProbe::preDecompress(ComponentInstance *instance, const DecompressRequest &request, CodecCapabilities &capabilities) {
	return callPreDecompress(_manager, instance, request, capabilities);
}

ComponentResult SelectorProbe::busy(ComponentInstance *instance) {
	ComponentResult result = callBusy(_manager, instance);

	// a component that does not know the selector has nothing to wait for
	return result == kBadComponentSelector ? kNoErr : result;
}

CodecPreference compareDecompressors(int currentOutput, uint16 currentSpeed, int candidateOutput, uint16 candidateSpeed) {
	if (currentOutput < kOutputRaw || currentOutput > kOutputHardware || candidateOutput < kOutputRaw || candidateOutput > kOutputHardware)
		return kInvalidOutputType;

	if (candidateOutput > currentOutput)
		return kTakeCandidateCodec;

	if (candidateOutput < currentOutput)
		return kKeepCurrentCodec;

	return effectiveSpeed(candidateSpeed) >= effectiveSpeed(currentSpeed) ? kKeepCurrentCodec : kTakeCandidateCodec;
}

ComponentResult findBestDecompressor(ComponentManager &manager, Version version, OSType format, uint8 bitmapType,
		const DecompressRequest &request, DecompressorChoice &choice, DecompressorProbe *probe) {
	SelectorProbe selectorProbe(manager);
	if (!probe)
		probe = &selectorProbe;

	// hardware is never offered, and a display without a bitmap type can only be written by the
	// engine
	DecompressRequest query = request;
	query.bitmapType = bitmapType;
	query.outputType = request.outputType == kOutputHardware ? kOutputBitmap : request.outputType;
	if (bitmapType == 0)
		query.outputType = kOutputRaw;

	choice.stickyError = kNoErr;

	Candidate current;
	const ComponentDescription looking(kDecompressorComponentType, format, 0);

	for (ComponentID id = manager.findNext(0, looking); id != 0; id = manager.findNext(id, looking)) {
		Candidate candidate;
		candidate.component = id;
		candidate.instance = choice.component == id ? choice.instance : manager.open(id);
		if (!candidate.instance)
			continue;

		CodecPreference preference = kTakeCandidateCodec;
		if (!askCandidate(*probe, version, choice, query, candidate)) {
			preference = kKeepCurrentCodec;
		} else if (current.instance) {
			preference = compareDecompressors(current.outputType, current.info.decompressionSpeed, candidate.outputType, candidate.info.decompressionSpeed);
			if (preference == kInvalidOutputType)
				choice.stickyError = kCodecInternalError;
		}

		if (preference != kTakeCandidateCodec) {
			closeCodec(manager, choice, candidate.instance);
			continue;
		}

		if (current.instance)
			closeCodec(manager, choice, current.instance);

		current = candidate;
	}

	if (!current.instance)
		return kCantOpenHandler;

	// the codec that the description held and that did not take part is not needed any more
	if (choice.instance && choice.instance != current.instance)
		manager.close(choice.instance);

	choice.info = current.info;
	choice.capabilities = current.capabilities;
	choice.component = current.component;
	choice.instance = current.instance;
	choice.outputType = (OutputType)current.outputType;
	return kNoErr;
}

} // End of namespace QuickTime
