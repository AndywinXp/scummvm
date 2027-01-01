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

#include "common/memstream.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "video/quicktime/codecs/qt_codecs.h"
#include "video/quicktime/common/pixel/converter.h"
#include "video/quicktime/modern/codec_cinepak.h"
#include "video/quicktime/modern/codec_formats.h"
#include "video/quicktime/modern/codec_rle.h"
#include "video/quicktime/modern/codec_rpza.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/icm.h"
#include "video/quicktime/modern/indexed.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The layout that the adapter writes for a depth that the codec wants: indices, X1R5G5B5 words,
// red, green, blue or alpha, red, green, blue.
Graphics::PixelFormat rawFormatOf(uint16 wantedPixelSize) {
	switch (wantedPixelSize) {
	case 16:
		return Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0);
	case 24:
		return Graphics::PixelFormat::createFormatRGB24();
	case 32:
		return Graphics::PixelFormat::createFormatARGB32();
	default:
		return Graphics::PixelFormat::createFormatCLUT8();
	}
}

// The adapters answer with the codes of the legacy protocol; the ICM knows the ones of the codec
// interface.
ComponentResult codecError(ComponentResult result) {
	return result == kCodecInvalidMedia ? (ComponentResult)kCodecBadDataErr : result;
}

// The accuracy that the codecs take for a normal request: they write pixels of a device of 256
// colours themselves up to it.
const uint32 kAccuracyNormal = 0x200;

// Above this accuracy the codecs leave the dither to the ICM.
const uint32 kAccuracyBest = 0x300;

// The capability of a codec that dithers for a display of 256 colours by itself.
const uint32 kIcmCanFastDither = 1 << 10;

const Graphics::PixelFormat kFormat555(2, 5, 5, 5, 0, 10, 5, 0, 0);
const Graphics::PixelFormat kFormat565(2, 5, 6, 5, 0, 11, 5, 0, 0);

// A table of colours that has nothing but greys, which the original treats as another kind of
// display.
bool isGrayTable(const byte *palette, uint colors) {
	for (uint i = 0; i < colors; i++) {
		if (palette[i * 3] != palette[i * 3 + 1] || palette[i * 3] != palette[i * 3 + 2])
			return false;
	}

	return true;
}

// The pixel size that the GIF decoder writes: the one of its destination when that is 8, 16 or 32 bits, 8 bits for the others
uint16 gifWantedPixelSize(PixelFormatTag destination, OSType format32) {
	if (destination == kPixel8Indexed)
		return 8;

	if (destination == kPixel16LE555 || destination == kPixel16LE565)
		return 16;

	if (destination == format32 || destination == kPixel32ARGB || destination == kPixel32ABGR || destination == kPixel32RGBA)
		return 32;

	return 8;
}

// The conversions that a decoder does itself when it writes a destination of another depth than the
// one of its data. The ICM converts every other pair of formats the same way for all the codecs.
enum OutputRule {
	kRuleNone,
	kRuleCinepak16,    // Cinepak writes 16 bit words with a checkerboard of rounding and truncating, unless the mode is plain srcCopy.
	kRuleRle,          // Animation writes the entries of a display of 256 colours from data of 16 or 24 bits, dithering them itself.
	kRuleRpza,         // RPZA writes 32 bits with a decoder of its own and 24 bits by shifting its 5 bit colours: 31 becomes 248.
	kRuleSvq3,         // Sorenson Video 3 writes 32 bit pixels only; every other destination is made from them by the ICM.
	kRuleMsvc,         // Microsoft Video 1 writes 8 bit indices or 15 bit colours in whole blocks of 4 pixels and nothing else.
	kRuleFlic,         // Autodesk Animator writes the pixels of the destination in the formats that it knows, else 32 bit pixels.
	kRuleYuv2,         // Component video writes 32 bit and 16 bit pixels and 24 bit ones in blue, green, red order, else 15 bit words.
	kRuleJpeg,         // JPEG writes 32 bit pixels, or 15 and 16 bit words for a display of 16 bits.
	kRuleSvq1,         // Sorenson Video 1 is converted from its planes like component video: the formats that it lists, else 15 bit words.
	kRuleIndeo3,       // Indeo 3 writes component video, which is converted like that of Sorenson Video 1.
	kRuleIndeo4,       // Indeo 4 writes the pixels of the display in the formats that it knows, else 15 bit words.
	kRuleH263,         // H.263 writes 32 bit pixels; in 3.0 component video converts them like it does for its own pictures.
	kRuleBmp,          // Windows bitmaps write indices, 15 bit words or 32 bit pixels in the pixel size that they ask for, and nothing else.
	kRuleGif           // GIF writes indices, 15 bit words or 32 bit pixels in the size of its destination when that is 8, 16 or 32 bits, and indices otherwise.
};

bool isMotionJpeg(OSType fourcc) {
	return fourcc == MKTAG('m', 'j', 'p', 'a') || fourcc == MKTAG('m', 'j', 'p', 'b') || fourcc == MKTAG('d', 'm', 'b', '1') || fourcc == MKTAG('a', 'v', 'r', ' ');
}

OutputRule ruleOf(OSType fourcc) {
	switch (fourcc) {
	case MKTAG('c', 'v', 'i', 'd'):
		return kRuleCinepak16;
	case MKTAG('r', 'l', 'e', ' '):
		return kRuleRle;
	case MKTAG('r', 'p', 'z', 'a'):
		return kRuleRpza;
	case MKTAG('S', 'V', 'Q', '3'):
		return kRuleSvq3;
	case MKTAG('m', 's', 'v', 'c'):
		return kRuleMsvc;
	case MKTAG('f', 'l', 'i', 'c'):
		return kRuleFlic;
	case MKTAG('y', 'u', 'v', '2'):
		return kRuleYuv2;
	case MKTAG('j', 'p', 'e', 'g'):
	case MKTAG('m', 'j', 'p', 'a'):
	case MKTAG('m', 'j', 'p', 'b'):
	case MKTAG('d', 'm', 'b', '1'):
	case MKTAG('a', 'v', 'r', ' '):
		return kRuleJpeg;
	case MKTAG('S', 'V', 'Q', '1'):
		return kRuleSvq1;
	case MKTAG('I', 'V', '3', '1'):
	case MKTAG('I', 'V', '3', '2'):
	case MKTAG('i', 'v', '3', '1'):
	case MKTAG('i', 'v', '3', '2'):
		return kRuleIndeo3;
	case MKTAG('I', 'V', '4', '1'):
		return kRuleIndeo4;
	case MKTAG('h', '2', '6', '3'):
		return kRuleH263;
	case MKTAG('W', 'R', 'L', 'E'):
		return kRuleBmp;
	case MKTAG('g', 'i', 'f', ' '):
		return kRuleGif;
	default:
		return kRuleNone;
	}
}

// The tag of the 32 bit format of the display (blue first in memory, then green, red and alpha):
// the pixels of the decoders that write 32 bits themselves.
OSType tag32() {
	return pixelFormatTagOf(Graphics::PixelFormat::createFormatBGRA32(), 0);
}

// Whether a rule applies to a destination: the formats that the codec writes itself.
bool ruleApplies(OutputRule rule, OSType tag, const Graphics::PixelFormat &destination) {
	switch (rule) {
	case kRuleCinepak16:
		return destination == kFormat555 || destination == kFormat565 || tag == kPixel8Indexed;
	case kRuleRpza:
		return tag == tag32() || destination.bytesPerPixel == 3;
	default:
		return false;
	}
}

// The rows of a picture of 5-6-5 words with the five bits of each component, the green widened by repeating its lowest bit.
void cutTo555(Graphics::Surface &picture, int top, int bottom) {
	top = MAX<int>(top, 0);
	bottom = MIN<int>(bottom, picture.h);

	for (int y = top; y < bottom; y++) {
		uint16 *row = (uint16 *)picture.getBasePtr(0, y);
		for (int x = 0; x < picture.w; x++)
			row[x] = (uint16)rgb565From555((row[x] & 0x1F) | ((row[x] >> 1) & 0x7FE0));
	}
}

// Keep the marks of the blocks of a Cinepak picture up to date with the sample that was just
// decoded.
void followBlocks(Common::ScopedPtr<CinepakBlocks> &blocks, const IcmFrame &frame) {
	if (!frame.data || !frame.description || !(frame.conditions & kConditionFirstBand))
		return;

	if (!blocks)
		blocks.reset(new CinepakBlocks(frame.description->video.width, frame.description->video.height));

	blocks->update(frame.data, frame.size);
}

// Motion-JPEG: whether the sample of the description is made of two fields, and whether the bottom
// field comes first
bool hasTwoFields(const SampleDescription &description, bool &bottomFirst) {
	for (uint i = 0; i < description.extensions.size(); i++) {
		const DescExtension &atom = description.extensions[i];
		if (atom.type == MKTAG('f', 'i', 'e', 'l')) {
			bottomFirst = atom.data.size() >= 2 && (atom.data[1] & 4) != 0;
			return !atom.data.empty() && atom.data[0] == 2;
		}
	}

	return false;
}

// A picture of two fields that is shown at half its size or less is made of the first field alone,
// which the original decodes into a picture of half the rows. The matrix of the sequence decides
// it, and the releases decide differently: 3.0 asks for half the size or less both ways, 4.1.2 and
// 5.02 for half the height or less, or for a destination that has half the height of the image.
bool showsFirstFieldOnly(const IcmFrame &frame, uint8 rule, bool &bottomFirst) {
	if (frame.accuracy > kAccuracyNormal || !hasTwoFields(*frame.description, bottomFirst))
		return false;

	const MatrixType type = matrixType(frame.matrix);
	if (type != kMatrixScale && type != kMatrixScaleTranslate)
		return false;

	const Fixed horizontal = ABS(frame.matrix.m[0][0]);
	const Fixed vertical = ABS(frame.matrix.m[1][1]);
	if (rule == 0)
		return horizontal <= 0x8000 && vertical <= 0x8000;

	// the rectangle that the picture lands in, which the frame has only when the codec writes the
	// destination itself
	Common::Rect shown = frame.sourceRect;
	transformRect(frame.matrix, shown);
	return vertical <= 0x8000 || shown.height() == (frame.description->video.height + 1) / 2;
}

// The rows of the other field become the ones of the first, so that the transfer scales the rows of
// a field, each twice. The original scales a picture of half the rows instead, which picks the same
// rows when the sizes are in an exact ratio and a row off at some places when they are not.
void repeatFieldRows(Graphics::Surface &picture, int top, int bottom, bool bottomFirst) {
	const size_t rowBytes = (size_t)picture.w * picture.format.bytesPerPixel;
	for (int y = MAX(top, 0) & ~1; y + 1 < MIN(bottom, (int)picture.h); y += 2) {
		const int from = bottomFirst ? y + 1 : y;
		const int to = bottomFirst ? y : y + 1;
		memcpy(picture.getBasePtr(0, to), picture.getBasePtr(0, from), rowBytes);
	}
}

} // End of anonymous namespace

// What an instance of the shim has besides the adapter's: the picture of the frame in the layout of
// the decoder, for the codecs that convert.
struct CodecShim::Instance {
	ComponentInstance *inner;
	Graphics::Surface scratch;
	uint16 wanted;       // The depth that the adapter said it writes.
	Common::ScopedPtr<RpzaDecoder32> rpza32;
	Common::ScopedPtr<CinepakBlocks> cinepak;
	Common::ScopedPtr<IndexedDevice> device;   // The lookup of the colour table of an indexed destination.
	byte devicePalette[256 * 3];
	uint deviceColors;
	Common::Array<byte> extensions;            // The atoms of the description after its fixed part, as the decoders read them.
	const SampleDescription *extensionsOf;     // The description that they were made from.
	OSType display;                            // The format of the display that the sequence draws to.
	bool offscreen;                            // The destination is the picture of a track that gives it to sprites, not a window.
	byte displayPalette[256 * 3];              // The colour table of that display, when it is indexed.
	uint displayColors;
	bool writesEntries;                        // The codec was asked to pick the entries of the display itself.
	bool writesRleEntries;                     // Animation writes the entries of the display from its 16 or 24 bit colours.
	bool scaledYuv;                            // Component video draws the picture scaled and cut into the destination.
	Common::ScopedPtr<QtCodec> scaledWriter;   // The decoder that does it, with its own picture of the frames.
	Common::ScopedPtr<QtCodec> entryWriter;    // The decoder that does it, with its own picture of the entries.
	const Graphics::Surface *entryPicture;     // Its picture of the frame that was decoded last.

	Instance() : inner(nullptr), wanted(0), deviceColors(0), extensionsOf(nullptr), display(0), displayColors(0), writesEntries(false), writesRleEntries(false), scaledYuv(false),
			entryPicture(nullptr) {
		memset(devicePalette, 0, sizeof(devicePalette));
		memset(displayPalette, 0, sizeof(displayPalette));
	}
	~Instance() { scratch.free(); }
};

CodecShim::CodecShim(const CodecProfile &profile, CodecFactory factory, Version version) : _profile(profile), _version(version),
		_inner(new QuickTimeModern::ComponentManager(version)), _adapter(0) {
	// The defects of the raw output belong to the module of 2.12; the decoders of the modern
	// releases are others
	_profile.releaseMask &= ~(kProfileRle32RawRuns | kProfileRpzaRawRuns | kProfileSmcSizeFactor);

	CodecAdapter *adapter = new CodecAdapter(_profile, factory, _version);
	ComponentInfo info;
	info.name = profile.name;
	_adapter = _inner->registerComponent(ComponentDescription(MKTAG('d', 'c', 'm', 'p'), profile.fourcc, MKTAG('a', 'p', 'p', 'l')), info, adapter,
		kRegisterOwned);
	if (!_adapter)
		delete adapter;
}

CodecShim::~CodecShim() {
}

CodecShim::Instance *CodecShim::instanceOf(ComponentInstance *instance) const {
	return (Instance *)storage(instance);
}

ComponentResult CodecShim::open(ComponentInstance *instance) {
	ComponentInstance *inner = _adapter ? _inner->open(_adapter) : nullptr;
	if (!inner)
		return kCantOpenHandler;

	Instance *shim = new Instance();
	shim->inner = inner;
	setStorage(instance, shim);
	return kNoErr;
}

void CodecShim::close(ComponentInstance *instance) {
	Instance *shim = instanceOf(instance);
	if (shim) {
		_inner->close(shim->inner);
		delete shim;
	}

	setStorage(instance, nullptr);
}

ComponentResult CodecShim::getCodecInfo(ComponentInstance *instance, CodecInfo &info) {
	return callGetCodecInfo(*_inner, instanceOf(instance)->inner, info);
}

namespace {

// The decoder of a codec that picks the entries of a display of 256 colours itself.
QtCodec *entryWriterOf(OutputRule rule, const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	switch (rule) {
	case kRuleFlic:
		return (QtCodec *)createFlicCodec(profile, width, height, depth, version);
	case kRuleYuv2:
		return (QtCodec *)createYuv2Codec(profile, width, height, depth, version);
	case kRuleSvq1:
		return (QtCodec *)createSvq1Codec(profile, width, height, depth, version);
	case kRuleH263:
		return (QtCodec *)createH263Codec(profile, width, height, depth, version);
	default:
		return nullptr;
	}
}

// Whether Animation writes the entries of the display itself: data of 16 or 24 bits that is copied
// at its own size to a display of 256 colours. A dithering copy of a higher accuracy than the
// normal one goes through a picture of the size of the data instead.
bool rleWritesEntries(const IcmFrame &frame, uint16 depth, uint displayColors) {
	if (frame.destinationFormat != kPixel8Indexed || !displayColors || (depth != 16 && depth != 24))
		return false;

	// a turned or skewed picture is decoded to a buffer of the display that the ICM turns; a scaled one is left to the converters
	const MatrixType type = matrixType(frame.matrix);
	if (frame.mask || type == kMatrixScale || type == kMatrixScaleTranslate || type == kMatrixPerspective || !frame.mode.isCopy())
		return false;

	return !((frame.mode.mode & kModeDitherCopy) && frame.accuracy > kAccuracyNormal);
}

void appendUint32(Common::Array<byte> &bytes, uint32 value) {
	bytes.push_back((byte)(value >> 24));
	bytes.push_back((byte)(value >> 16));
	bytes.push_back((byte)(value >> 8));
	bytes.push_back((byte)value);
}

// The atoms that follow the fixed part of a description, as the file has them: the size, which
// counts its own eight bytes, the type and the data.
void serializeExtensions(const SampleDescription &description, Common::Array<byte> &bytes) {
	bytes.clear();
	for (uint i = 0; i < description.extensions.size(); i++) {
		const DescExtension &atom = description.extensions[i];
		appendUint32(bytes, 8 + atom.data.size());
		appendUint32(bytes, atom.type);
		for (uint j = 0; j < atom.data.size(); j++)
			bytes.push_back(atom.data[j]);
	}
}

void fillRequest(const IcmFrame &frame, DescriptionPalette &palette, const Common::Array<byte> &extensions, DecompressRequest &request) {
	const SampleDescription &description = *frame.description;

	request.width = description.video.width;
	request.height = description.video.height;
	request.depth = description.video.depth;
	request.sourceRect = Common::Rect(request.width, request.height);
	request.destRect = request.sourceRect;
	request.outputType = kOutputRaw;
	request.sequenceId = (int32)frame.sequenceId;
	request.accuracy = frame.accuracy;
	if (descriptionPalette(description, palette)) {
		request.palette = palette.rgb;
		request.paletteSize = (uint16)palette.colors;
	}

	if (description.video.clutId == 0 && description.video.hasColorTable)
		request.colorTable = &description.video.colorTable;

	if (!extensions.empty()) {
		request.extensions = extensions.data();
		request.extensionsSize = extensions.size();
	}
}

// Convert the rows of a band from the picture of the decoder to the destination the way the decoder
// does it.
void convertBand(OutputRule rule, const Graphics::Surface &image, Graphics::Surface &destination, const IcmFrame &frame, const CinepakBlocks *blocks) {
	const int top = MAX<int>(frame.startLine, 0);
	const int bottom = MIN<int>(MIN<int>(frame.stopLine, image.h), destination.h);
	const int width = MIN<int>(image.w, destination.w);
	const bool wide565 = destination.format == kFormat565;
	// the rounding that Cinepak does at 16 bits is off for a plain copy and on for every other mode
	const bool dither = frame.mode.mode != kModeSrcCopy;

	PixelChannel channel[3];
	for (int i = 0; i < 3; i++)
		channel[i].init(image.format, i + 1);

	const uint sourceBytes = image.format.bytesPerPixel;
	const uint destinationBytes = destination.format.bytesPerPixel;

	for (int y = top; y < bottom; y++) {
		const byte *in = (const byte *)image.getBasePtr(0, y);
		byte *out = (byte *)destination.getBasePtr(0, y);

		for (int x = 0; x < width; x++, in += sourceBytes, out += destinationBytes) {
			const uint32 pixel = pixelWordAt(in, sourceBytes);

			const byte red = (byte)channel[0].of(pixel);
			const byte green = (byte)channel[1].of(pixel);
			const byte blue = (byte)channel[2].of(pixel);
			uint32 word;

			if (rule == kRuleCinepak16) {
				// a pixel is truncated when its column and row have the same parity and rounded
				// when they differ, but for the pixels of the blocks that the walk of the frame
				// found
				bool rounded = ((x + y) & 1) != 0;
				if (blocks && blocks->swapsRounding(x, y))
					rounded = !rounded;

				word = (dither && rounded) ? rgb555Rounded(red, green, blue) : rgb555Truncated(red, green, blue);
				if (wide565)
					word = rgb565From555(word);
			} else {
				// the five bits of a component are the top ones of its eight
				word = rgb555Truncated(red, green, blue);
				if (wide565)
					word = rgb565From555(word);
				else
					word = destination.format.RGBToColor((byte)(((word >> 10) & 0x1F) << 3), (byte)(((word >> 5) & 0x1F) << 3), (byte)((word & 0x1F) << 3));
			}

			setPixelWordAt(out, destinationBytes, word);
		}
	}
}

} // End of anonymous namespace

ComponentResult CodecShim::preDecompress(ComponentInstance *instance, const IcmFrame &frame, CodecWants &wants) {
	Instance *shim = instanceOf(instance);
	DescriptionPalette palette;
	DecompressRequest request;
	serializeExtensions(*frame.description, shim->extensions);
	shim->extensionsOf = frame.description;
	shim->display = frame.destinationFormat;
	shim->offscreen = frame.offscreen;
	shim->writesEntries = false;
	shim->writesRleEntries = false;
	shim->displayColors = frame.palette ? MIN<uint>(frame.paletteSize, 256) : 0;
	if (shim->displayColors)
		memcpy(shim->displayPalette, frame.palette, shim->displayColors * 3);

	fillRequest(frame, palette, shim->extensions, request);

	// a bitmap of a depth that the release does not know is refused
	const bool bmp = _profile.fourcc == MKTAG('W', 'R', 'L', 'E');
	if (bmp && !bmpAcceptsDepth(request.depth, _version))
		return kCodecBadDataErr;

	CodecCapabilities capabilities;
	const ComponentResult result = callPreDecompress(*_inner, shim->inner, request, capabilities);
	if (result != kNoErr)
		return codecError(result);

	// the grey tables of a bitmap are named by the id of the colour table, not by the depth
	if (bmp)
		capabilities.wantedPixelSize = bmpWantedPixelSize(request.depth, frame.description->video.clutId, _version);

	// GIF writes the pixel size of its destination when that is 8, 16 or 32 bits
	if (_profile.fourcc == MKTAG('g', 'i', 'f', ' '))
		capabilities.wantedPixelSize = gifWantedPixelSize(frame.destinationFormat, tag32());

	shim->wanted = capabilities.wantedPixelSize;

	// The adapter writes the layout of the depth that it wants without scaling, masking or
	// blending: the ICM has to do all of that. It also writes to any direct destination, which is
	// how the codec shows up with the 32 bit format of the display.
	wants = CodecWants();
	wants.extendWidth = 0;
	wants.extendHeight = 0;
	wants.bandMin = (uint16)request.height;
	wants.bandInc = (uint16)request.height;

	// Cinepak wants its frames in order: after a frame that went into the picture of the codec the
	// next one goes there as well
	if (_profile.fourcc == MKTAG('c', 'v', 'i', 'd'))
		wants.flags |= kIcmSequenceSensitive;

	// These two take the frame that makes their picture again for a key frame only (the later
	// releases run them in the base decompressor)
	wants.keyFrameToRebuild = _profile.fourcc == MKTAG('c', 'v', 'i', 'd') || _profile.fourcc == MKTAG('h', '2', '6', '3');

	// these decoders work on blocks of four pixels and ask for the room to write the ones that
	// stick out of the picture, which keeps them from drawing straight into a destination
	const OutputRule rule = ruleOf(_profile.fourcc);
	if (rule == kRuleCinepak16 || rule == kRuleRpza || rule == kRuleMsvc || rule == kRuleSvq1 || rule == kRuleIndeo4) {
		wants.extendWidth = (uint16)((4 - (request.width & 3)) & 3);
		wants.extendHeight = (uint16)((4 - (request.height & 3)) & 3);
	}

	// H.263 works on blocks of eight pixels and writes all of them, so its band is as high as the
	// extended picture
	if (rule == kRuleSvq1)
		wants.flags |= kIcmRequiresOffscreen;

	if (rule == kRuleH263) {
		wants.flags |= kIcmRequiresOffscreen;
		wants.extendWidth = (uint16)((8 - (request.width & 7)) & 7);
		wants.extendHeight = (uint16)((8 - (request.height & 7)) & 7);
		wants.bandMin = (uint16)(request.height + wants.extendHeight);
		wants.bandInc = wants.bandMin;
	}

	// JPEG has no pictures of indices: a grey one is made of red, green and blue like the others,
	// for the displays that have them
	const Graphics::PixelFormat raw = rawFormatOf(capabilities.wantedPixelSize);
	if (raw.bytesPerPixel == 1 && rule != kRuleJpeg) {
		// the layout is the one of the data; grey data has the tag of its grey depth, which the run
		// length codec of 3.0 does not ask for, nor any release when the display has 256 colours
		const bool grey = rule == kRuleBmp ? capabilities.wantedPixelSize > 32 : (rule == kRuleGif ? false : descriptionIsGrey(request.depth));
		const uint bits = rule == kRuleBmp || rule == kRuleGif ? capabilities.wantedPixelSize & 31 : descriptionDataDepth(request.depth);
		const bool plain = _profile.fourcc == MKTAG('r', 'l', 'e', ' ') && bits < 8 &&
			(_version < kVersion4_12 || frame.destinationFormat == kPixel8Indexed);
		wants.pixelFormats.push_back(grey && !plain ? (OSType)(0x20 + bits) : (OSType)(bits ? bits : 8));
		return kNoErr;
	}

	// a bitmap writes the pixel map of the size that it asked for: 15 bit words, or the 32 bit
	// pixels of the display
	if (rule == kRuleBmp || rule == kRuleGif) {
		wants.pixelFormats.push_back(capabilities.wantedPixelSize == 32 ? tag32() : pixelFormatTagOf(raw, 0));
		return kNoErr;
	}

	// Animation of 24 bits writes the 15 bit words of a display of 16 bits itself, cutting the colours, which the ICM leaves as they are
	if (rule == kRuleRle && descriptionDataDepth(request.depth) == 24 && frame.destinationFormat == kPixel16LE555 && frame.mode.isCopy()) {
		wants.pixelFormats.push_back(pixelFormatTagOf(rawFormatOf(16), 0));
		return kNoErr;
	}

	// Animation of 16 or 24 bits writes the entries of a display of 256 colours itself
	if (rule == kRuleRle && rleWritesEntries(frame, request.depth, shim->displayColors)) {
		shim->writesRleEntries = true;
		wants.flags |= kIcmCanRemapColor;
		wants.pixelFormats.push_back(kPixel8Indexed);
		return kNoErr;
	}

	// The later releases of H.263 write 32 bit pixels and nothing else, like Sorenson Video 3; 3.0
	// hands its pictures to the converter of component video, which is below
	if (rule == kRuleH263 && _version >= kVersion4_12) {
		wants.pixelFormats.push_back(tag32());
		return kNoErr;
	}

	// Sorenson Video 3 writes 32 bit pixels, with the alpha plane of the stream when it has one,
	// and nothing else
	if (rule == kRuleSvq3) {
		// a display of 5-6-5 words gets its pixels from the decoder, with the six bits of green
		if (frame.destinationFormat == kPixel16LE565)
			wants.pixelFormats.push_back(kPixel16LE565);

		wants.pixelFormats.push_back(tag32());
		return kNoErr;
	}

	// Microsoft Video 1 has no writer of 32 bit pixels either: it names the 15 bit words that it
	// decodes and the ICM converts them
	if (rule == kRuleMsvc) {
		wants.pixelFormats.push_back(pixelFormatTagOf(raw, 0));
		return kNoErr;
	}

	// Autodesk Animator writes the destination itself when it is of a format that it knows: it
	// keeps the pixels of the picture in the destination, whose colours it has taken from its table
	// when it drew them. Any other destination gets 32 bit pixels, which the ICM converts.
	if (rule == kRuleFlic) {
		const OSType requested = frame.destinationFormat;
		if (requested == kPixel8Indexed && shim->displayColors) {
			// a display of 256 colours: the decoder dithers with the lookup of the display and
			// writes entries
			shim->writesEntries = true;
			wants.flags |= kIcmCanRemapColor | kIcmCanFastDither;
			wants.pixelFormats.push_back(requested);
			return kNoErr;
		}

		const bool known = requested == tag32() || requested == kPixel32ARGB || requested == kPixel24RGB || requested == kPixel24BGR ||
			requested == kPixel16LE555 || requested == kPixel16LE565;
		wants.pixelFormats.push_back(known ? requested : tag32());
		return kNoErr;
	}

	// JPEG writes the pixel format of a display of 32 or 16 bits, and 32 bit pixels for any other
	if (rule == kRuleJpeg) {
		const OSType requested = frame.destinationFormat;
		const bool known = requested == tag32() || requested == kPixel32ARGB || requested == kPixel32ABGR || requested == kPixel32RGBA ||
			requested == kPixel16LE555 || requested == kPixel16LE565;
		wants.pixelFormats.push_back(known ? requested : tag32());
		return kNoErr;
	}

	// Indeo 4 writes the 32 bit formats, 24 bit pixels with blue first and the two 16 bit formats
	// of the display; a 24 bit display with red first is given blue first and the others 15 bit
	// words, which the ICM converts
	if (rule == kRuleIndeo4) {
		const OSType requested = frame.destinationFormat;
		const bool known = requested == tag32() || requested == kPixel32ARGB || requested == kPixel32ABGR || requested == kPixel32RGBA ||
			requested == kPixel24BGR || requested == kPixel16LE555 || requested == kPixel16LE565;
		wants.pixelFormats.push_back(known ? requested : (requested == kPixel24RGB ? (OSType)kPixel24BGR : (OSType)kPixel16LE555));
		return kNoErr;
	}

	// Component video makes the entries of a display of 256 colours itself when the picture is a
	// dithering copy of the normal accuracy; with the other transfer modes it makes 15 bit words,
	// as it does for the displays that have no colour table. 3.0 hands the pictures of Sorenson
	// Video 1 and of H.263 to it; 4.1.2 and 5.02 make the entries of Sorenson Video 1 with a
	// converter of their own, which does not scale.
	const bool componentVideo = rule == kRuleYuv2 || rule == kRuleSvq1 || (rule == kRuleH263 && _version < kVersion4_12);
	// Component video of 24 bits draws a picture that goes to a display of 32 bits scaled and cut by
	// itself, at the normal accuracy
	shim->scaledYuv = false;

	// 4.1.2 and 5.02 convert the planes of Sorenson Video 1 to the rectangle that a picture that is made
	// smaller goes to in one step, for the displays of 15, 16 and 32 bits. The image compression
	// manager hands the scaling to that converter only when the picture is reduced (not made larger
	// in either direction) and nothing cuts it, not even a rectangle, as when it lands partly outside
	// the destination: the other pictures are converted whole and then scaled and cut
	const bool reduced = (frame.matrix.m[0][0] < 0x10000 || frame.matrix.m[1][1] < 0x10000) && frame.matrix.m[0][0] <= 0x10000 && frame.matrix.m[1][1] <= 0x10000;
	const bool cutByRegion = frame.mask != nullptr;
	const bool scalesPlanes = rule == kRuleSvq1 && _version >= kVersion4_12 && reduced && !cutByRegion &&
		matrixType(frame.matrix) <= kMatrixScaleTranslate && frame.matrix.m[0][0] > 0 && frame.matrix.m[1][1] > 0 &&
		((OSType)frame.destinationFormat == tag32() || frame.destinationFormat == kPixel32ARGB || frame.destinationFormat == kPixel32ABGR ||
			frame.destinationFormat == kPixel32RGBA || frame.destinationFormat == kPixel24BGR || frame.destinationFormat == kPixel16LE555 ||
			frame.destinationFormat == kPixel16LE565);
	if (scalesPlanes) {
		shim->scaledYuv = true;
		wants.flags &= ~(uint32)kIcmRequiresOffscreen;
		wants.flags |= kIcmCanScale | kIcmCanSrcExtract | kIcmCanClipRectangular;
		wants.pixelFormats.push_back(frame.destinationFormat);
		return kNoErr;
	}

	if ((rule == kRuleYuv2 || (rule == kRuleSvq1 && _version < kVersion4_12)) && frame.accuracy < kAccuracyBest && frame.destinationFormat != kPixel8Indexed &&
			matrixType(frame.matrix) <= kMatrixScaleTranslate &&
			frame.matrix.m[0][0] > 0 && frame.matrix.m[1][1] > 0 &&
			((OSType)frame.destinationFormat == tag32() || frame.destinationFormat == kPixel32ARGB ||
				(rule == kRuleYuv2 && (frame.destinationFormat == kPixel24BGR || frame.destinationFormat == kPixel16LE555 || frame.destinationFormat == kPixel16LE565)))) {
		shim->scaledYuv = true;
		wants.flags &= ~(uint32)kIcmRequiresOffscreen;
		wants.flags |= kIcmCanScale | kIcmCanSrcExtract | kIcmCanClipRectangular;
		wants.pixelFormats.push_back(frame.destinationFormat);
		return kNoErr;
	}

	// A display of one bit gets the levels of grey of the luma alone, which the dither of the display turns to black and white
	if ((rule == kRuleSvq1 || rule == kRuleYuv2 || (rule == kRuleH263 && _version < kVersion4_12)) && frame.destinationFormat == 1 &&
			matrixType(frame.matrix) <= kMatrixTranslate) {
		wants.pixelFormats.push_back(tag32());
		return kNoErr;
	}

	if (componentVideo && frame.destinationFormat == kPixel8Indexed && shim->displayColors && !isGrayTable(shim->displayPalette, shim->displayColors) &&
			frame.accuracy < kAccuracyBest && frame.mode.mode == kModeDitherCopy) {
		// it picks the entries for the rectangle that the picture lands in, scaled and cut as the
		// matrix and the source say
		const bool scales = rule != kRuleSvq1 || _version < kVersion4_12;
		shim->writesEntries = true;
		wants.flags |= kIcmCanRemapColor | kIcmCanFastDither;
		if (scales)
			wants.flags |= kIcmCanScale | kIcmCanSrcExtract;

		wants.pixelFormats.push_back(kPixel8Indexed);
		return kNoErr;
	}

	// Component video converts to the formats that it lists as direct ones, the 24 bit pictures of
	// the display among them; the others get 15 bit words, which the ICM converts
	if (rule == kRuleYuv2 || rule == kRuleSvq1 || rule == kRuleIndeo3 || rule == kRuleH263) {
		const OSType requested = frame.destinationFormat;

		// component video and Sorenson Video 1 leave the 24 bit pictures in the order of the memory
		// to the converters
		const bool writesRgb24 = !frame.offscreen || (rule != kRuleYuv2 && rule != kRuleSvq1);
		const bool known = requested == tag32() || requested == kPixel32ARGB || requested == kPixel32ABGR || requested == kPixel32RGBA ||
			(writesRgb24 && requested == kPixel24RGB) || requested == kPixel24BGR || requested == kPixel16LE555 || requested == kPixel16LE565;
		wants.pixelFormats.push_back(known ? requested : kPixel16LE555);
		return kNoErr;
	}

	// the decoder of 32 bits writes every picture of the sequence, so that it keeps the state of
	// the frames; a device of 24 bits has no converter from 15 bit words, so the codec offers 32
	// bit pixels first for it, as the original does, and the picture has the shifted colours of the
	// decoder
	const bool decodesIn32 = (OSType)frame.destinationFormat == tag32() || frame.destinationFormat == kPixel24RGB || frame.destinationFormat == kPixel24BGR;
	if (rule == kRuleRpza && decodesIn32) {
		wants.pixelFormats.push_back(tag32());
		return kNoErr;
	}

	// a display of 1, 2 or 4 bits is none of the formats that the decoder writes for itself: it offers the 32 bit pixels first, then the
	// 15 bit words, and the picture is made in the first
	if (rule == kRuleRpza && frame.destinationFormat <= 4) {
		wants.pixelFormats.push_back(tag32());
		wants.pixelFormats.push_back(pixelFormatTagOf(raw, 0));
		return kNoErr;
	}

	// a device of 256 colours, at the size of the picture, is also written by the decoder itself,
	// which dithers for it; the formats of full colour come first, for the frames that go through a
	// picture of the codec
	const bool dithersItself = rule == kRuleRpza && frame.destinationFormat == kPixel8Indexed && matrixType(frame.matrix) <= kMatrixTranslate;

	// Cinepak writes the format of the destination when it is one that it knows, and otherwise 15
	// bit words, which the ICM converts: the picture of a device of 1, 2 or 4 bits carries the
	// rounding of the 15 bit words
	if (rule == kRuleCinepak16) {
		const OSType requested = frame.destinationFormat;
		if (requested == tag32() || requested == kPixel24RGB || requested == kPixel16LE555 || requested == kPixel16LE565) {
			wants.pixelFormats.push_back(requested);
		} else if (requested == kPixel8Indexed && frame.mode.mode == kModeDitherCopy && frame.accuracy <= kAccuracyNormal &&
				matrixType(frame.matrix) <= kMatrixTranslate) {
			// a device of 256 colours that the picture is dithered for, at its own size: the
			// decoder dithers the pixels itself
			wants.pixelFormats.push_back(requested);
		} else {
			wants.pixelFormats.push_back(kPixel16LE555);
			wants.pixelFormats.push_back(tag32());
		}

		return kNoErr;
	}

	// A decoder of 15 bit words writes the 5-6-5 words of the display itself, which leaves what it does not decode as it was
	if (raw == kFormat555 && frame.destinationFormat == kPixel16LE565)
		wants.pixelFormats.push_back(kPixel16LE565);

	// The list of the decoder starts with the 32 bit pixels for a display of 256 colours, as it does for one of 4 bits or less, and goes on with the 15 bit words
	if (rule == kRuleRpza && frame.destinationFormat == kPixel8Indexed)
		wants.pixelFormats.push_back(tag32());

	wants.pixelFormats.push_back(pixelFormatTagOf(raw, 0));
	if (wants.pixelFormats[0] != tag32())
		wants.pixelFormats.push_back(tag32());

	// the destinations that this decoder converts to itself
	if (rule == kRuleRpza)
		wants.pixelFormats.push_back(pixelFormatTagOf(Graphics::PixelFormat::createFormatRGB24(), 0));

	if (dithersItself)
		wants.pixelFormats.push_back(kPixel8Indexed);

	return kNoErr;
}

ComponentResult CodecShim::bandDecompress(ComponentInstance *instance, const IcmFrame &frame, uint16 &completion) {
	Instance *shim = instanceOf(instance);

	DescriptionPalette palette;
	DecompressRequest request;
	if (shim->extensionsOf != frame.description) {
		serializeExtensions(*frame.description, shim->extensions);
		shim->extensionsOf = frame.description;
	}

	fillRequest(frame, palette, shim->extensions, request);
	request.wantedPixelSize = shim->wanted;
	request.compressed = frame.data;
	request.compressedSize = frame.size;
	request.frameNumber = frame.frameNumber;
	request.startRow = frame.startLine;
	request.stopRow = frame.stopLine;
	request.firstBand = (frame.conditions & kConditionFirstBand) != 0;
	request.destination = frame.destination;

	completion = 0;

	const OutputRule rule = ruleOf(_profile.fourcc);

	// a JPEG picture is converted differently for a display of 16 bits, which the decoder is told
	// with the bitmap type it knows
	if (rule == kRuleJpeg)
		request.bitmapType = frame.destination && frame.destination->format.bytesPerPixel == 2 ? kBitmapRgb555 : kBitmapArgb32;

	// H.263 converts the frames that are drawn and only decodes the ones that catch up; the bitmap
	// type, which is none for a frame that no display gets, tells it which is which. 3.0 lists the
	// packed formats that component video converts and, last, the pixel size of the destination: a
	// destination in the format of that size, drawn as it is, gets the pixels of the decoder, and
	// the bitmap type then names the format that it writes.
	if (rule == kRuleH263) {
		const bool drawn = frame.destination && !(frame.callerFlags & kFrameCatchUp);
		const bool formatWanted = frame.destinationFormat == kPixel24RGB || frame.destinationFormat == kPixel32ARGB;
		const bool direct = _version >= kVersion4_12 ||
			(formatWanted && matrixType(frame.matrix) <= kMatrixTranslate && !frame.mask && !frame.toImageBuffer);
		const bool decoderConverts = _version < kVersion4_12 && direct;
		const uint8 converted = frame.destinationFormat == kPixel24RGB ? (uint8)kBitmapRgb888 : (uint8)kBitmapRgba32;
		request.bitmapType = !drawn ? 0 : (decoderConverts ? converted : (uint8)kBitmapArgb32);
	}

	request.lowDepthDisplay = shim->display == 1 || shim->display == 2 || shim->display == 4;

	// Sorenson Video 1 adds noise to the luma of a picture that it writes to a display of 15 or 16
	// bits, which it is told with the bitmap type it knows; so is the picture that a display of 1, 2
	// or 4 bits is made from, which the converter writes as 15 bit words
	if (rule == kRuleSvq1 && (shim->display == kPixel16LE555 || shim->display == kPixel16LE565 || (shim->offscreen && shim->display == kPixel24RGB) ||
			shim->display == 1 || shim->display == 2 || shim->display == 4))
		request.bitmapType = shim->display == kPixel16LE565 ? kBitmapRgb565 : kBitmapRgb555;
	else if (rule == kRuleSvq1 && _version >= kVersion4_12 && frame.destination && frame.destination->format.bytesPerPixel == 2)
		request.bitmapType = frame.destination->format == kFormat565 ? kBitmapRgb565 : kBitmapRgb555;

	// 3.0 converts a picture of high accuracy to the words of a destination of 15 or 16 bits itself,
	// which a display of 256 colours has as its middle step, and leaves the other destinations to
	// the converters of 32 bits
	if (rule == kRuleSvq1 && _version < kVersion4_12 && frame.accuracy >= kAccuracyBest) {
		if (frame.destination && frame.destination->format.bytesPerPixel == 2)
			request.bitmapType = frame.destination->format == kFormat565 ? kBitmapRgb565 : kBitmapRgb555;
		else
			request.bitmapType = 0;
	}

	// the picture of a display of one bit is the levels of grey of the luma, which the decoder is told with the bitmap type of black and white
	if ((rule == kRuleSvq1 || rule == kRuleYuv2 || (rule == kRuleH263 && _version < kVersion4_12)) && shim->display == 1 &&
			matrixType(frame.matrix) <= kMatrixTranslate)
		request.bitmapType = kBitmapMono;

	// 5.0.2 moves the pixels of the 32 bit formats that have the alpha in front of the others as
	// floating point numbers, which changes some of them: the decoder is told the format
	if (rule == kRuleSvq1 && _version >= kVersion5_02) {
		if (shim->display == kPixel32ARGB)
			request.bitmapType = kBitmapArgb32;
		else if (shim->display == kPixel32ABGR)
			request.bitmapType = kBitmapAbgr32;
	}

	// Indeo 4 converts with the tables of the pixel size of the display, which it is told with the
	// bitmap type it knows
	if (rule == kRuleIndeo4 && frame.destination) {
		const Graphics::PixelFormat &format = frame.destination->format;
		if (format.bytesPerPixel == 2)
			request.bitmapType = format == kFormat565 ? kBitmapRgb565 : kBitmapRgb555;
		else if (format.bytesPerPixel == 3)
			request.bitmapType = kBitmapBgr888;
		else
			request.bitmapType = kBitmapArgb32;
	}

	// the decoder that writes the entries of a display of 256 colours keeps their picture
	if (shim->writesEntries && frame.destinationFormat == kPixel8Indexed && shim->displayColors) {
		const bool hadWriter = shim->entryWriter.get() != nullptr;
		if (!shim->entryWriter)
			shim->entryWriter.reset(entryWriterOf(rule, _profile, request.width, request.height, request.depth, _version));

		if (!shim->entryWriter)
			return kCodecParamErr;

		if (!shim->extensions.empty() && !hadWriter)
			shim->entryWriter->setDescriptionExtensions(shim->extensions.data(), shim->extensions.size());

		// the lookup is the one of the colour table of the display, whatever picture the band goes
		// to
		DisplayEntries display;
		display.palette = shim->displayPalette;
		display.colors = shim->displayColors;
		display.misalignment = (uint)frame.destinationRect.left & 7;

		// a picture that is written into a place of another size than its own is stretched and cut
		// by the decoder
		const bool inPlace = frame.destination && frame.destination->w == request.width && frame.destination->h == request.height;
		if (rule != kRuleFlic && frame.destination && !inPlace) {
			display.columns = frame.destination->w;
			display.rows = frame.destination->h;
			display.xScale = frame.matrix.m[0][0];
			display.yScale = frame.matrix.m[1][1];
			display.source = frame.sourceRect;
		}

		if (rule == kRuleFlic) {
			IcmFrame lookupFrame = frame;
			lookupFrame.destinationFormat = kPixel8Indexed;
			lookupFrame.palette = shim->displayPalette;
			lookupFrame.paletteSize = shim->displayColors;
			display.dither = deviceOf(shim, lookupFrame).ditherLookup();
		}

		if ((frame.conditions & kConditionFirstBand) || !shim->entryPicture) {
			Common::MemoryReadStream stream(frame.data, frame.size);
			shim->entryPicture = shim->entryWriter->decodeIndexed(stream, display);
			if (!shim->entryPicture)
				return kCodecBadDataErr;
		}

		if (!frame.destination || frame.destination->format.bytesPerPixel != 1)
			return kNoErr;

		// the rows of the band, which are the rows of the picture unless it was stretched
		const bool stretched = display.columns > 0;
		const int top = stretched ? 0 : MAX<int>(frame.startLine, 0);
		const int bottom = MIN<int>(stretched ? shim->entryPicture->h : MIN<int>(frame.stopLine, shim->entryPicture->h), frame.destination->h);
		const int width = MIN<int>(shim->entryPicture->w, frame.destination->w);
		for (int y = top; y < bottom; y++)
			memcpy(frame.destination->getBasePtr(0, y), shim->entryPicture->getBasePtr(0, y), (size_t)width);

		return kNoErr;
	}

	if (shim->scaledYuv && frame.destination && !frame.toImageBuffer && (frame.conditions & kConditionFirstBand)) {
		const SampleDescription &description = *frame.description;
		const bool hadWriter = shim->scaledWriter.get() != nullptr;
		if (!shim->scaledWriter)
			shim->scaledWriter.reset(entryWriterOf(rule, _profile, request.width, request.height, request.depth, _version));

		if (!shim->scaledWriter)
			return kCodecParamErr;

		if (!shim->extensions.empty() && !hadWriter)
			shim->scaledWriter->setDescriptionExtensions(shim->extensions.data(), shim->extensions.size());

		ScaledDraw draw;
		draw.source = frame.sourceRect;
		draw.target = frame.destinationRect;
		draw.visible = frame.visibleRect.isEmpty() ? frame.destinationRect : frame.visibleRect;
		draw.xScale = frame.matrix.m[0][0];
		draw.yScale = frame.matrix.m[1][1];
		draw.dataSize = description.video.dataSize;
		Common::MemoryReadStream stream(frame.data, frame.size);
		return shim->scaledWriter->drawScaled(stream, draw, *frame.destination) ? (ComponentResult)kNoErr : (ComponentResult)kCodecBadDataErr;
	}

	if (shim->writesRleEntries && frame.destination && frame.destination->format.bytesPerPixel == 1 && frame.palette) {
		if (!(frame.conditions & kConditionFirstBand))
			return kNoErr;

		const bool dither = (frame.mode.mode & kModeDitherCopy) != 0;
		return decodeRleIndexed(frame.data, frame.size, request.depth, dither, *frame.destination, deviceOf(shim, frame), frame.destinationColumn) ? (ComponentResult)kNoErr : (ComponentResult)kCodecBadDataErr;
	}

	if (rule == kRuleRpza && (OSType)frame.destinationFormat == tag32())
		return decodeRpza32(shim, frame);

	if (rule == kRuleRpza && frame.destinationFormat == kPixel8Indexed && frame.destination && frame.palette) {
		if (!(frame.conditions & kConditionFirstBand))
			return kNoErr;

		const SampleDescription &description = *frame.description;
		return decodeRpzaIndexed(frame.data, frame.size, description.video.width, description.video.height, *frame.destination, deviceOf(shim, frame)) ?
			(ComponentResult)kNoErr : (ComponentResult)kCodecBadDataErr;
	}

	// a decoder that converts to the destination decodes into a picture of its own first
	const bool converts = frame.destination && ruleApplies(rule, frame.destinationFormat, frame.destination->format);
	if (!converts) {
		const ComponentResult plain = codecError(callDecompressBand(*_inner, shim->inner, request));
		if (plain == kNoErr && rule == kRuleCinepak16)
			followBlocks(shim->cinepak, frame);

		// The kernels of JPEG cut the pixels of a 5-6-5 display to five bits per component and repeat the lowest bit of the green
		if (plain == kNoErr && rule == kRuleJpeg && frame.destination && frame.destination->format == kFormat565)
			cutTo555(*frame.destination, frame.startLine, frame.stopLine);

		bool bottomFirst = false;
		if (plain == kNoErr && isMotionJpeg(_profile.fourcc) && frame.destination &&
				showsFirstFieldOnly(frame, _version >= kVersion4_12 ? 1 : 0, bottomFirst))
			repeatFieldRows(*frame.destination, frame.startLine, frame.stopLine, bottomFirst);

		return plain;
	}

	const Graphics::PixelFormat raw = rawFormatOf(shim->wanted);
	if (shim->scratch.w != request.width || shim->scratch.h != request.height || shim->scratch.format != raw) {
		shim->scratch.free();
		shim->scratch.create(request.width, request.height, raw);
	}

	request.destination = &shim->scratch;
	const ComponentResult result = codecError(callDecompressBand(*_inner, shim->inner, request));
	if (result != kNoErr)
		return result;

	if (rule == kRuleCinepak16)
		followBlocks(shim->cinepak, frame);

	if (frame.destination->format.bytesPerPixel == 1) {
		shim->cinepak->writeIndexed(shim->scratch, *frame.destination, frame.startLine, frame.stopLine, deviceOf(shim, frame));
		return kNoErr;
	}

	convertBand(rule, shim->scratch, *frame.destination, frame, shim->cinepak.get());
	return kNoErr;
}

const IndexedDevice &CodecShim::deviceOf(Instance *shim, const IcmFrame &frame) const {
	// the lookup follows the colour table of the destination
	if (!shim->device || shim->deviceColors != frame.paletteSize || memcmp(shim->devicePalette, frame.palette, frame.paletteSize * 3) != 0) {
		shim->deviceColors = MIN<uint>(frame.paletteSize, 256);
		memcpy(shim->devicePalette, frame.palette, shim->deviceColors * 3);
		shim->device.reset(new IndexedDevice(_version));
		shim->device->setPalette(frame.destinationFormat, shim->devicePalette, shim->deviceColors);
	}

	return *shim->device;
}

ComponentResult CodecShim::decodeRpza32(Instance *shim, const IcmFrame &frame) const {
	const SampleDescription &description = *frame.description;
	if (!shim->rpza32)
		shim->rpza32.reset(new RpzaDecoder32(description.video.width, description.video.height));

	// only the first band of a frame carries the sample
	if ((frame.conditions & kConditionFirstBand) && !shim->rpza32->decode(frame.data, frame.size))
		return kCodecBadDataErr;

	if (!frame.destination)
		return kNoErr;

	const Graphics::Surface &picture = shim->rpza32->picture();
	const int top = MAX<int>(frame.startLine, 0);
	const int bottom = MIN<int>(MIN<int>(frame.stopLine, description.video.height), frame.destination->h);
	const int width = MIN<int>(description.video.width, frame.destination->w);
	for (int y = top; y < bottom; y++) {
		if (frame.destination->format == picture.format) {
			memcpy(frame.destination->getBasePtr(0, y), picture.getBasePtr(0, y), (size_t)width * 4);
			continue;
		}

		for (int x = 0; x < width; x++) {
			byte red, green, blue;
			picture.format.colorToRGB(picture.getPixel(x, y), red, green, blue);
			frame.destination->setPixel(x, y, frame.destination->format.RGBToColor(red, green, blue));
		}
	}

	return kNoErr;
}

ComponentResult CodecShim::flush(ComponentInstance *instance) {
	return kNoErr;
}

bool CodecShim::isDescriptionEquivalent(ComponentInstance *instance, const SampleDescription &first, const SampleDescription &second) {
	if (!ImageCodec::isDescriptionEquivalent(instance, first, second))
		return false;

	return _profile.fourcc != MKTAG('W', 'R', 'L', 'E') || bmpDescriptionsEquivalent(first, second, _version);
}

ComponentID registerModernCodec(QuickTime::ComponentManager &manager, Version version, const CodecProfile &profile, CodecFactory factory,
		OSType manufacturer) {
	CodecShim *shim = new CodecShim(profile, factory, version);
	ComponentInfo info;
	info.name = profile.name;
	const ComponentID id = manager.registerComponent(ComponentDescription(kImageCodecComponentType, profile.fourcc, manufacturer), info, shim, kRegisterOwned);
	if (!id)
		delete shim;

	return id;
}

namespace {

struct BuiltinCodec {
	OSType fourcc;
	CodecFactory factory;
	OSType manufacturer;
	uint32 capability;   // The capability that a release needs to have the codec; 0 for every release.
};

// The decoders of the modern engine, behind the 'imdc' shim
const BuiltinCodec kBuiltinCodecs[] = {
	{MKTAG('c', 'v', 'i', 'd'), createCinepakCodec, MKTAG('a', 'p', 'p', 'l'), 0},
	{MKTAG('r', 'p', 'z', 'a'), createRpzaCodec, MKTAG('a', 'p', 'p', 'l'), 0},
	{MKTAG('r', 'l', 'e', ' '), createRleCodec, MKTAG('a', 'p', 'p', 'l'), 0},
	{MKTAG('s', 'm', 'c', ' '), createSmcCodec, MKTAG('a', 'p', 'p', 'l'), 0},
	{MKTAG('r', 'a', 'w', ' '), createRawCodec, MKTAG('a', 'p', 'p', 'l'), 0},
	{MKTAG('m', 's', 'v', 'c'), createMsvcCodec, MKTAG('a', 'p', 'p', 'l'), 0},
	{MKTAG('f', 'l', 'i', 'c'), createFlicCodec, MKTAG('a', 'p', 'p', 'l'), 0},
	{MKTAG('y', 'u', 'v', '2'), createYuv2Codec, MKTAG('a', 'p', 'p', 'l'), 0},
	{MKTAG('j', 'p', 'e', 'g'), createJpegCodec, MKTAG('a', 'p', 'p', 'l'), 0},
	{MKTAG('m', 'j', 'p', 'a'), createMjpaCodec, MKTAG('a', 'p', 'p', 'l'), 0},
	{MKTAG('m', 'j', 'p', 'b'), createMjpbCodec, MKTAG('a', 'p', 'p', 'l'), 0},
	{MKTAG('a', 'v', 'r', ' '), createAvrCodec, MKTAG('a', 'p', 'p', 'l'), 0},
	{MKTAG('d', 'm', 'b', '1'), createDmb1Codec, MKTAG('a', 'p', 'p', 'l'), 0},
	{MKTAG('S', 'V', 'Q', '3'), createSvq3Codec, MKTAG('S', 'M', 'I', ' '), kCapSvq3Codec},
	{MKTAG('S', 'V', 'Q', '1'), createSvq1Codec, MKTAG('S', 'V', 'i', 's'), 0},
	{MKTAG('I', 'V', '3', '2'), createIndeo3Codec, MKTAG('i', 'n', 't', 'l'), kCapIndeo3Codec},
	{MKTAG('I', 'V', '3', '1'), createIndeo3Codec, MKTAG('i', 'n', 't', 'l'), kCapIndeo3Codec},
	{MKTAG('i', 'v', '3', '2'), createIndeo3Codec, MKTAG('i', 'n', 't', 'l'), kCapIndeo3Codec},
	{MKTAG('i', 'v', '3', '1'), createIndeo3Codec, MKTAG('i', 'n', 't', 'l'), kCapIndeo3Codec},
	{MKTAG('I', 'V', '4', '1'), createIndeo4Codec, MKTAG('i', 'n', 't', 'l'), 0},
	{MKTAG('h', '2', '6', '3'), createH263Codec, MKTAG('a', 'p', 'p', 'l'), 0},
	{MKTAG('W', 'R', 'L', 'E'), createBmpCodec, MKTAG('a', 'p', 'p', 'l'), 0},
	{MKTAG('g', 'i', 'f', ' '), createGifCodec, MKTAG('a', 'p', 'p', 'l'), 0}
};

} // End of anonymous namespace

uint registerModernCodecs(QuickTime::ComponentManager &manager, Version version, const ModernCapabilities &capabilities) {
	uint registered = 0;

	for (uint i = 0; i < ARRAYSIZE(kBuiltinCodecs); i++) {
		if (kBuiltinCodecs[i].capability && !capabilities.has((Capability)kBuiltinCodecs[i].capability))
			continue;

		const CodecProfile *profile = findBuiltinProfile(kBuiltinCodecs[i].fourcc);
		if (profile && registerModernCodec(manager, version, *profile, kBuiltinCodecs[i].factory, kBuiltinCodecs[i].manufacturer))
			registered++;
	}

	return registered;
}

uint registerModernCodecs(QuickTime::ComponentManager &manager, Version version) {
	return registerModernCodecs(manager, version, ModernCapabilities());
}

void codecFeedExtension(OSType format, Version version, uint16 width, uint16 height, uint16 &columns, uint16 &rows) {
	columns = 0;
	rows = 0;

	const OutputRule rule = ruleOf(format);
	if (rule != kRuleCinepak16 && rule != kRuleRpza && rule != kRuleMsvc && rule != kRuleSvq1 && rule != kRuleIndeo4)
		return;

	// Sorenson Video 1 gives its planes to the sprites exactly as big as the picture from 4.1.2 on
	if (rule == kRuleSvq1 && version >= kVersion4_12)
		return;

	columns = (uint16)((4 - (width & 3)) & 3);
	rows = (uint16)((4 - (height & 3)) & 3);
}

} // End of namespace QuickTimeModern
