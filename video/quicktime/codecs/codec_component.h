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

#include "common/array.h"
#include "common/rect.h"
#include "graphics/pixelformat.h"
#include "graphics/surface.h"
#include "image/codecs/codec.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/common/pixel/converter.h"
#include "video/quicktime/common/pixel/dither.h"
#include "video/quicktime/component.h"
#include "video/quicktime/display.h"

namespace QuickTime {

/**
 * Who writes the pixels that reach the display.
 *
 * The negotiation of the legacy releases ranks the output types of the
 * decompressors that can decode a format: hardware first, then bitmap, then
 * raw, and the faster decompressor within a type.
 */
enum OutputType {
	kOutputRaw = 1,     // The codec writes its own layout, the engine converts and dithers.
	kOutputBitmap = 2,  // The codec writes the layout of the display itself.
	kOutputHardware = 3 // Straight to display memory: never offered, there is no such display.
};

/** Results of the decompressor selectors that callers compare against. */
enum CodecError {
	kCodecParamErr = -50,
	kCodecInvalidMedia = -2008,
	kCodecInternalError = -2034,
	kCodecConditionErr = -8972, // PreDecompress settled on another output type than the one asked for.
	kCodecNothingToBlitErr = -8976
};

/**
 * The selectors of component type 'dcmp'.
 *
 * The standard ones, below zero, belong to the component manager.
 */
enum DecompressorSelector {
	kSelectorGetCodecInfo = 0,
	kSelectorPreDecompress = 5,
	kSelectorDecompressBand = 6,
	kSelectorBusy = 7
};

/** The layout of the pixels that a bitmap output has to produce. */
enum BitmapType {
	kBitmapDib = 1,
	kBitmapMono = 2,
	kBitmapPacked4 = 3,
	kBitmapPlanar4 = 4,
	kBitmapIndex8 = 5,
	kBitmapRgb555 = 6,
	kBitmapRgb565 = 7,
	kBitmapPlanar16 = 8,
	kBitmapRgb888 = 9,
	kBitmapBgr888 = 11,
	kBitmapRgb565Swapped = 12,
	kBitmapArgb32 = 13,
	kBitmapRgba32 = 14,
	kBitmapAbgr32 = 15,
	kBitmapBgra32 = 16,
	kBitmapUyvy = 22
};

/** Flags of CodecCapabilities::flags. */
enum CodecCapabilityFlags {
	kCodecCanScale = 1 << 0
};

/** What GetCodecInfo answers. */
struct CodecInfo {
	Common::String typeName;
	uint16 version;
	OSType vendor;
	uint32 decompressFlags;    // The flags of the component description: what the codec can do.
	uint16 decompressionSpeed; // 0 is the slowest class, ranked as 0x10000.
	uint32 formatFlags;
	uint16 minimumWidth;
	uint16 minimumHeight;
	uint16 revisionLevel;      // The revision of the codec, in its own numbering.

	CodecInfo() : version(0), vendor(0), decompressFlags(0), decompressionSpeed(0), formatFlags(0), minimumWidth(0), minimumHeight(0),
		revisionLevel(0) {}
};

/** What PreDecompress fills in: how the codec wants to be called. */
struct CodecCapabilities {
	uint32 flags;
	uint16 wantedPixelSize;
	uint16 extendWidth;  // The codec works on whole blocks: the destination is extended to this multiple.
	uint16 extendHeight;
	uint16 bandMinimum;  // Smallest number of rows per call.
	uint16 bandIncrement;
	OutputType outputType;

	CodecCapabilities() : flags(0), wantedPixelSize(0), extendWidth(1), extendHeight(1), bandMinimum(0), bandIncrement(0), outputType(kOutputRaw) {}
};

/**
 * One call of PreDecompress or DecompressBand.
 *
 * This is the typed form of the parameter block of the original. The first
 * group of fields is the call itself. The image description group is what the
 * original codecs read through the description that owns the block; the
 * adapter needs it to negotiate and to build the right decoder.
 *
 * With kOutputRaw the destination holds the layout of the codec (the pixel
 * format of the surface says which one) and the adapter converts between
 * layouts without scaling or dithering. With kOutputBitmap it holds display
 * pixels and the converter finishes the job. Without a destination the call
 * only decodes, which is how the state of a sequence is rebuilt after a seek.
 */
struct DecompressRequest {
	const byte *compressed;
	uint32 compressedSize;
	int32 frameNumber;
	int32 startRow;
	int32 stopRow;             // One past the last row of this band.
	Common::Rect sourceRect;
	Common::Rect destRect;
	const Matrix *matrix;      // 0 for none.
	uint8 bitmapType;          // What the display asked for, a BitmapType.
	OutputType outputType;     // PreDecompress: the type asked for. DecompressBand: the one that was chosen.
	Graphics::Surface *destination;
	FrameConverter *converter; // Finishes the job for codecs that write raw pixels.
	const DitherTable *dither;
	int32 sequenceId;

	uint16 width;              // Size and depth of the samples. The grey depths are 33, 34, 36 and 40.
	uint16 height;
	uint16 depth;
	const byte *palette;       // Colour table of the description as RGB triplets, 0 for none.
	const ColorTable *colorTable; // The table that the description holds, with its 16 bit components; 0 when it holds none.
	uint16 paletteSize;        // Entries of the colour table, 0 for every entry of the depth.
	uint16 wantedPixelSize;    // The pixel size that the decompressor answered to PreDecompress, 0 when it was not asked.
	bool firstBand;            // False for the later bands of a frame that is already decoded.
	const byte *extensions;    // The atoms of the description after its fixed part, as in the file; 0 for none.
	uint32 extensionsSize;     // Their size in bytes.
	uint32 accuracy;           // The accuracy of the sequence, 512 being the normal one.
	bool lowDepthDisplay;      // The display has 1, 2 or 4 bits: its pixels are made from 15 bit words.

	DecompressRequest() : compressed(0), compressedSize(0), frameNumber(0), startRow(0), stopRow(0), matrix(0), bitmapType(0),
		outputType(kOutputRaw), destination(0), converter(0), dither(0), sequenceId(0), width(0), height(0), depth(0), palette(0),
		colorTable(0), paletteSize(0), wantedPixelSize(0), firstBand(true), extensions(0), extensionsSize(0), accuracy(0x200), lowDepthDisplay(false) {}
};

/**
 * The parameter block of the PreDecompress selector.
 *
 * It travels through ComponentManager::call.
 */
struct PreDecompressParams {
	const DecompressRequest *request;
	CodecCapabilities *capabilities;

	PreDecompressParams() : request(0), capabilities(0) {}
};

/**
 * A decompressor of the legacy releases: component type 'dcmp'.
 *
 * A game that reimplements a codec module in its engine derives from this
 * class and registers it with the runtime.
 *
 * Through ComponentManager::call the parameters are a CodecInfo for selector 0,
 * a PreDecompressParams for 5, a const DecompressRequest for 6 and nothing for
 * 7. The typed callers below build them.
 */
class DecompressorComponent : public Component {
public:
	DecompressorComponent() : _callInstance(0) {}

	virtual ComponentResult getCodecInfo(CodecInfo &info) = 0;
	virtual ComponentResult preDecompress(const DecompressRequest &request, CodecCapabilities &capabilities) = 0;
	virtual ComponentResult decompressBand(const DecompressRequest &request) = 0;
	virtual ComponentResult busy() { return kNoErr; }

	bool canDo(int16 selector) const override;
	ComponentResult dispatch(ComponentInstance *instance, int16 selector, void *params) override;

protected:
	/**
	 * The instance that the typed call in progress arrived on.
	 *
	 * It is 0 for a direct call of a typed method.
	 */
	ComponentInstance *callInstance() const { return _callInstance; }

private:
	ComponentInstance *_callInstance;
};

/**
 * @name Typed calls of a decompressor instance
 *
 * They go through the component manager.
 */
//@{
ComponentResult callGetCodecInfo(ComponentManager &manager, ComponentInstance *instance, CodecInfo &info);
ComponentResult callPreDecompress(ComponentManager &manager, ComponentInstance *instance, const DecompressRequest &request, CodecCapabilities &capabilities);
ComponentResult callDecompressBand(ComponentManager &manager, ComponentInstance *instance, const DecompressRequest &request);
ComponentResult callBusy(ComponentManager &manager, ComponentInstance *instance);
//@}

/**
 * A decompressor of the modern releases: component type 'imdc'.
 *
 * The protocol has BeginBand, DrawBand and EndBand, and capabilities with
 * lists of pixel formats. Only the skeleton is declared here.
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
 * Bits of CodecProfile::releaseMask.
 *
 * They say which release behaviours the wrapped codec follows.
 */
enum ProfileReleases {
	kProfileCinepakBands = 1 << 0,  // Band pieces are cut at the rows of the release.
	kProfileRle32RawRuns = 1 << 1,  // Raw runs and palette entry of the 2.12 Animation module.
	kProfileSmcSizeFactor = 1 << 2, // Size factor of scaled Graphics output of 2.12.
	kProfileRawCopyLimit = 1 << 3,  // The raw copy is limited by the destination size.
	kProfileRpzaRawRuns = 1 << 4,   // Four colour runs of the 2.12 Apple Video raw decoder.
	kProfileWrapped = 1 << 5        // The decoder is a QtCodec (qt_codecs.h) and is told how the frames leave.
};

/** Bits of CodecProfile::scaledOutputs. */
enum ProfileScales {
	kScaleHalf = 1 << 0,
	kScaleDouble = 1 << 1
};

/**
 * Indexes of CodecProfile::componentFlags.
 *
 * The modules of 1.1 and 2.01 are 16 bit programs, the ones of 2.12 are 32 bit.
 */
enum ModuleIndex {
	kModule16Bit = 0,
	kModule32Bit = 1
};

/**
 * The "QuickTime mode" of a codec as data.
 *
 * It says how a ScummVM codec is driven so that the output is the one of the
 * original: one generic adapter reads the profile, and a codec that needs code
 * of its own gets a wrapper around the ScummVM decoder (qt_codecs.h). The
 * ladder says how much of that there is: 0 reuse as is, 1 reuse and finish with
 * the shared kernels, 2 reuse with a small hook in the codec, 3 a native
 * implementation.
 *
 * The members after releaseMask describe the negotiation, what PreDecompress
 * answers. A profile that leaves them zero is the plain case: raw output only,
 * the depth of the sample as pixel size and no scaling.
 */
struct CodecProfile {
	OSType fourcc;
	const char *name;
	uint8 ladder;
	uint8 minVersion;           // Index into the Version table: the first release that ships the codec.
	uint8 maxVersion;
	uint8 outputTypes;          // Bit 0 raw, bit 1 bitmap.
	uint8 scaledOutputs;        // ProfileScales: the sizes the codec writes itself.
	uint16 decompressionSpeed;  // The value of the legacy ranking.
	uint16 extendWidth;         // Raw output.
	uint16 extendHeight;
	Graphics::PixelFormat nativeFormat; // What the wrapped codec produces for the usual depth.
	uint32 releaseMask;           // ProfileReleases: which release behaviours apply.

	uint32 formatFlags;         // CodecInfo::formatFlags.
	uint32 componentFlags[2];   // Flags of the descriptor and decompressFlags of the info, per ModuleIndex.
	uint16 wantedPixelSize;     // 0 for the depth of the samples without the grey flag.
	uint64 depthMask;           // Bit n: depth n is accepted, grey depths included. 0 for every depth.
	uint64 rawOnlyDepthMask;    // Depths that answer raw output at once, without scaling.
	uint16 rawOnlyExtendWidth;
	uint16 rawOnlyExtendHeight;
	uint16 matrixExtendWidth;   // A matrix that is not a plain scale gets raw output at 1:1 with these extends.
	uint16 matrixExtendHeight;
	uint16 bitmapExtendHeight;  // Bitmap output at 1:1, doubled for double size and halved for half size.
	uint32 bitmapTypes;         // Bit n: bitmap type n is written as bitmap output.
	uint32 bitmapTypes212;      // The types that only the 32 bit module of 2.12 adds.
	bool halfSizeIn212;         // Half size exists in the 32 bit module of 2.12 only.
	bool alwaysRaw;             // No bitmap writers and no scaling: the matrix is not looked at.
};

/** Creates the decoder of one sample description. */
typedef Image::Codec *(*CodecFactory)(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);

/**
 * A component over an Image::Codec.
 *
 * It negotiates according to the profile, calls the wrapped codec for a frame
 * and serves the bands from the decoded frame, then applies the shared kernels
 * to reach the display model.
 *
 * Built with a factory, every opened instance has a decoder of its own and so
 * its own inter frame state. Built with a decoder object, the adapter serves
 * all its instances with that one object.
 */
class CodecAdapter : public DecompressorComponent {
public:
	CodecAdapter(const CodecProfile &profile, Image::Codec *codec, Version version);
	CodecAdapter(const CodecProfile &profile, CodecFactory factory, Version version);
	~CodecAdapter() override;

	ComponentResult open(ComponentInstance *instance) override;
	void close(ComponentInstance *instance) override;

	ComponentResult getCodecInfo(CodecInfo &info) override;
	ComponentResult preDecompress(const DecompressRequest &request, CodecCapabilities &capabilities) override;
	ComponentResult decompressBand(const DecompressRequest &request) override;

	const CodecProfile &profile() const { return _profile; }

private:
	struct State;

	State *stateFor(ComponentInstance *instance);
	State *currentState();
	ComponentResult negotiate(State &state, const DecompressRequest &request, CodecCapabilities &caps) const;
	ComponentResult decodeFrame(State &state, const DecompressRequest &request);
	bool isLastFrame(const State &state, const DecompressRequest &request) const;
	void rememberFrame(State &state, const DecompressRequest &request) const;
	ComponentResult writeRows(State &state, const DecompressRequest &request);

	CodecProfile _profile;
	Version _version;
	CodecFactory _factory;
	Image::Codec *_sharedCodec;
	Common::Array<State *> _states;
	State *_defaultState;
};

class Runtime;

/**
 * Registers a ScummVM codec as a QuickTime component.
 *
 * This is how the built-in set is registered and how a game registers a codec
 * it already has in its engine. The adapter keeps a copy of the profile and
 * owns @p codec; the component manager owns the adapter (kRegisterOwned) and
 * deletes it when the registration ends.
 *
 * @param runtime  The runtime whose component manager and release are used.
 * @return The component, or 0 when the manager refused the registration.
 */
ComponentID registerImageCodec(Runtime &runtime, const CodecProfile &profile, Image::Codec *codec, OSType manufacturer);

/** The same for a component manager of its own. */
ComponentID registerImageCodec(ComponentManager &manager, Version version, const CodecProfile &profile, Image::Codec *codec, OSType manufacturer);

/**
 * The profile of a built-in codec.
 *
 * @param fourcc  'cvid', 'rpza', 'rle ', 'smc ' or 'raw '.
 * @return The profile, or 0 for any other format.
 */
const CodecProfile *findBuiltinProfile(OSType fourcc);

/**
 * Registers the built-in decompressors of a release.
 *
 * There are five of them, with the descriptors, names and versions of the
 * modules of the original. The modern releases get none: they decode through
 * 'imdc' components. The component manager owns what is registered.
 *
 * @return How many decompressors were registered.
 */
uint registerBuiltinCodecs(ComponentManager &manager, Version version);

/**
 * Creates the component of a decompressor of the Photo-JPEG and Indeo modules.
 *
 * @param format  'jpeg', 'IV31', 'IV32', 'iv31', 'iv32' or 'YVU9'.
 * @return The component, for the caller to register, or 0 for any other format.
 */
Component *createIndeoJpegComponent(OSType format, Version version);

/**
 * Registers the Photo-JPEG and Indeo decompressors of a release.
 *
 * The descriptors, names and versions are the ones of the built-in set of the release
 * (component/builtin.h). Indeo 3 has four of them, one for each spelling of its format, and the raw
 * Indeo module exists in the first two releases only. The component manager owns what is
 * registered.
 *
 * @return How many decompressors were registered.
 */
uint registerIndeoJpegCodecs(ComponentManager &manager, Version version);

} // End of namespace QuickTime

#endif
