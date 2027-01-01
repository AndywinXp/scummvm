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

#ifndef VIDEO_QUICKTIME_CODECS_CODEC_COMPONENT_H
#define VIDEO_QUICKTIME_CODECS_CODEC_COMPONENT_H

#include "common/rect.h"
#include "graphics/pixelformat.h"
#include "graphics/surface.h"
#include "image/codecs/codec.h"

#include "video/quicktime/component.h"
#include "video/quicktime/common/pixel/converter.h"
#include "video/quicktime/common/pixel/dither.h"
#include "video/quicktime/display.h"

namespace QuickTime {

/** Who writes the final display pixels: the negotiation of the original ranked HARDWARE > BITMAP > RAW and then speed. */
enum OutputType {
	kOutputRaw = 1,    // the codec writes its own layout, the engine converts and dithers
	kOutputBitmap = 2, // the codec writes the display layout itself
	kOutputHardware = 3 // direct to display memory: never offered, there is no such display
};

struct CodecInfo {
	Common::String typeName;
	uint16 version;
	OSType vendor;
	uint16 decompressionSpeed; // 0 means the slowest class (0x10000 when ranked)
	uint32 formatFlags;
	uint16 minimumWidth;
	uint16 minimumHeight;
	CodecInfo() : version(0), vendor(0), decompressionSpeed(0), formatFlags(0), minimumWidth(0), minimumHeight(0) {}
};

/** What PreDecompress fills in: how the codec wants to be called. */
struct CodecCapabilities {
	uint32 flags;
	uint16 wantedPixelSize;
	uint16 extendWidth;  // the codec reads/writes whole blocks: the destination is extended to this multiple
	uint16 extendHeight;
	uint16 bandMinimum;  // smallest number of rows per call
	uint16 bandIncrement;
	OutputType outputType;
	CodecCapabilities() : flags(0), wantedPixelSize(0), extendWidth(1), extendHeight(1), bandMinimum(0), bandIncrement(0), outputType(kOutputRaw) {}
};

/** One call of PreDecompress or DecompressBand: the typed form of the original parameter block. */
struct DecompressRequest {
	const byte *compressed;
	uint32 compressedSize;
	int32 frameNumber;
	int32 startRow;
	int32 stopRow;             // one past the last row of this band
	Common::Rect sourceRect;
	Common::Rect destRect;
	const Matrix *matrix;      // 0: none
	uint8 bitmapType;          // what the display asked for (BMP_TYPE of the original, pinned in 06)
	OutputType outputType;     // the one chosen by the negotiation
	Graphics::Surface *destination;
	FrameConverter *converter; // for codecs that write raw pixels and want the engine to finish the job
	const DitherTable *dither;
	int32 sequenceId;
	DecompressRequest() : compressed(0), compressedSize(0), frameNumber(0), startRow(0), stopRow(0), matrix(0), bitmapType(0),
		outputType(kOutputRaw), destination(0), converter(0), dither(0), sequenceId(0) {}
};

/**
 * Legacy flavour: component type 'dcmp', selectors 0 (info), 5 (PreDecompress), 6 (DecompressBand), 7 (Busy).
 * A game that reimplements a .QTC module in its engine derives from this class and registers it with the runtime.
 */
class DecompressorComponent : public Component {
public:
	virtual ComponentResult getCodecInfo(CodecInfo &info) = 0;
	virtual ComponentResult preDecompress(const DecompressRequest &request, CodecCapabilities &capabilities) = 0;
	virtual ComponentResult decompressBand(const DecompressRequest &request) = 0;
	virtual ComponentResult busy() { return kNoErr; }

	bool canDo(int16 selector) const override;
	ComponentResult dispatch(ComponentInstance *instance, int16 selector, void *params) override;
};

/**
 * Modern flavour: component type 'imdc', the ICM protocol (BeginBand/DrawBand/EndBand, capabilities with pixel format lists).
 * Same idea, other selectors and structures; only the skeleton is sketched here.
 */
class ImageCodecComponent : public Component {
public:
	virtual ComponentResult getCodecInfo(CodecInfo &info) = 0;
	virtual ComponentResult predecompress(const DecompressRequest &request, CodecCapabilities &capabilities) = 0;
	virtual ComponentResult beginBand(const DecompressRequest &request) = 0;
	virtual ComponentResult drawBand(const DecompressRequest &request) = 0;
	virtual ComponentResult endBand(const DecompressRequest &request, ComponentResult result) { return result; }
};

/**
 * The "QuickTime mode" of a codec as data: how a ScummVM codec is driven so that the output is the one of the original
 * for a release. One generic adapter reads the profile; a codec that needs code of its own gets a subclass.
 * The ladder (06_codecs_qt_mode.md): 0 reuse as is, 1 reuse and finish with the shared kernels, 2 reuse with a small
 * hook in the codec, 3 native implementation.
 */
struct CodecProfile {
	OSType fourcc;
	const char *name;
	uint8 ladder;
	uint8 minVersion;           // index into the Version table, first release that ships the codec
	uint8 maxVersion;
	uint8 outputTypes;          // bit 0 raw, bit 1 bitmap
	uint8 scaledOutputs;        // bit 0 half size, bit 1 double size produced by the codec itself
	uint16 decompressionSpeed;  // value used by the legacy ranking
	uint16 extendWidth;
	uint16 extendHeight;
	Graphics::PixelFormat nativeFormat; // what the wrapped codec produces
	uint32 releaseMask;           // which release behaviours apply
};

/**
 * Generic adapter: a Component over an Image::Codec. It negotiates according to the profile, calls the wrapped codec
 * for the frame (bands are served from the decoded frame unless the profile says the codec works per band), and applies
 * the shared kernels to reach the display model.
 */
class CodecAdapter : public DecompressorComponent {
public:
	CodecAdapter(const CodecProfile &profile, Image::Codec *codec, Version version);
	~CodecAdapter() override;

	ComponentResult getCodecInfo(CodecInfo &info) override;
	ComponentResult preDecompress(const DecompressRequest &request, CodecCapabilities &capabilities) override;
	ComponentResult decompressBand(const DecompressRequest &request) override;

private:
	const CodecProfile &_profile;
	Image::Codec *_codec;
	Version _version;
};

class Runtime;

/**
 * One line registration of a ScummVM codec as a QuickTime component, the way the built-in set is registered
 * and the way a game registers a codec it already has in its engine. The adapter owns `codec`.
 */
ComponentID registerImageCodec(Runtime &runtime, const CodecProfile &profile, Image::Codec *codec, OSType manufacturer);

} // End of namespace QuickTime

#endif
