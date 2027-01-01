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

#ifndef VIDEO_QUICKTIME_COMPONENT_NEGOTIATION_H
#define VIDEO_QUICKTIME_COMPONENT_NEGOTIATION_H

#include "common/endian.h"

#include "video/quicktime/codecs/codec_component.h"
#include "video/quicktime/component.h"

namespace QuickTime {

/**
 * The component type of the legacy decompressors; the subtype is the fourcc of
 * the video sample description.
 */
static const OSType kDecompressorComponentType = MKTAG('d', 'c', 'm', 'p');

/**
 * How the negotiation asks a candidate. The default goes through
 * ComponentManager::call, with the typed callers of the codecs.
 */
class DecompressorProbe {
public:
	virtual ~DecompressorProbe() {}
	virtual ComponentResult getCodecInfo(ComponentInstance *instance, CodecInfo &info) = 0;
	virtual ComponentResult preDecompress(ComponentInstance *instance, const DecompressRequest &request, CodecCapabilities &capabilities) = 0;
	virtual ComponentResult busy(ComponentInstance *instance) = 0;
};

class SelectorProbe : public DecompressorProbe {
public:
	explicit SelectorProbe(ComponentManager &manager) : _manager(manager) {}

	ComponentResult getCodecInfo(ComponentInstance *instance, CodecInfo &info) override;
	ComponentResult preDecompress(ComponentInstance *instance, const DecompressRequest &request, CodecCapabilities &capabilities) override;
	ComponentResult busy(ComponentInstance *instance) override;

private:
	ComponentManager &_manager;
};

/**
 * The codec that a sample description holds, and what the negotiation made of
 * it.
 */
struct DecompressorChoice {
	ComponentID component;          // in: the codec that the description holds already (0: none); out: the winner
	ComponentInstance *instance;    // same, open
	CodecInfo info;
	CodecCapabilities capabilities; // as the winner reported them
	OutputType outputType;          // what the frames are decoded to: the reported type, never hardware
	ComponentResult stickyError;    // a movie error that the negotiation raised (kCodecInternalError), else 0

	DecompressorChoice() : component(0), instance(nullptr), outputType(kOutputRaw), stickyError(kNoErr) {}
};

enum CodecPreference {
	kKeepCurrentCodec,
	kTakeCandidateCodec,
	kInvalidOutputType // keeps the current codec and raises kCodecInternalError
};

/**
 * The ranking of two decompressors: the higher output type (RAW 1, BITMAP 2, HARDWARE 3) wins; the
 * same output type goes by the decompression speeds, where 0 means 0x10000 and a smaller number is
 * faster; the candidate has to be faster to replace the current codec, so a tie keeps the one that
 * the registry found first.
 */
CodecPreference compareDecompressors(int currentOutput, uint16 currentSpeed, int candidateOutput, uint16 candidateSpeed);

/**
 * The negotiation of the legacy releases ('dcmp'); the ICM selection of the modern ones is a
 * separate rule. Finds the decompressor for a video sample description of the given format: every
 * component {'dcmp', format} in registry order is opened, asked for its info and for its
 * capabilities (PreDecompress with the request and the display's bitmap type), and ranked; the
 * losers are closed. Hardware output is never offered. Answers kCantOpenHandler when no component
 * qualifies. The winner stays open in `choice`.
 */
ComponentResult findBestDecompressor(ComponentManager &manager, Version version, OSType format, uint8 bitmapType,
	const DecompressRequest &request, DecompressorChoice &choice, DecompressorProbe *probe = nullptr);

} // End of namespace QuickTime

#endif
