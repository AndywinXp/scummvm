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

#ifndef VIDEO_QUICKTIME_MODERN_ICM_H
#define VIDEO_QUICKTIME_MODERN_ICM_H

#include "common/array.h"
#include "common/ptr.h"
#include "graphics/surface.h"

#include "video/quicktime/codecs/codec_component.h"
#include "video/quicktime/common/atoms.h"
#include "video/quicktime/component.h"
#include "video/quicktime/component/modern_manager.h"
#include "video/quicktime/modern/capabilities.h"
#include "video/quicktime/modern/compositor.h"

namespace QuickTimeModern {

class EffectContext;
class IndexedDevice;

/** The type of the codec components of the modern engine ('imdc'). */
static const QuickTime::OSType kImageCodecComponentType = MKTAG('i', 'm', 'd', 'c');

/**
 * The selectors of the image codec components that the ICM calls; the standard
 * selectors are below zero.
 */
enum ImageCodecSelector {
	kImageCodecGetCodecInfo = 0x0000,       // params: QuickTime::CodecInfo *
	kImageCodecPreDecompress = 0x0005,      // params: ImageCodecPreDecompressParams *
	kImageCodecBandDecompress = 0x0006,     // params: ImageCodecBandParams *
	kImageCodecBusy = 0x0007,               // no params
	kImageCodecFlush = 0x000E,              // no params: the next frame is a key frame or a seek
	kImageCodecIsImageDescriptionEquivalent = 0x0010, // params: ImageCodecEquivalentParams *
	kImageCodecSetTimeBase = 0x0017,        // params: the time base of the sequence
	kImageCodecFlushFrame = 0x0019,         // params: the index of the frame
	kImageCodecHitTestDataWithFlags = 0x0023 // params: ImageCodecHitTestParams *
};

/**
 * The pixel formats that codecs and the ICM name: the depth for the indexed and
 * the classic big endian formats, a four character code for the others.
 */
enum PixelFormatTag : uint32 {
	kPixel1Mono = 0x00000001,
	kPixel2Indexed = 0x00000002,
	kPixel4Indexed = 0x00000004,
	kPixel8Indexed = 0x00000008,
	kPixel16BE555 = 0x00000010,
	kPixel24RGB = 0x00000018,
	kPixel32ARGB = 0x00000020,
	kPixel1Gray = 0x00000021,
	kPixel2Gray = 0x00000022,
	kPixel4Gray = 0x00000024,
	kPixel8Gray = 0x00000028,
	kPixel16LE555 = MKTAG('L', '5', '5', '5'),
	kPixel16BE565 = MKTAG('B', '5', '6', '5'),
	kPixel16LE565 = MKTAG('L', '5', '6', '5'),
	kPixel16BE5551 = MKTAG('5', '5', '5', '1'),
	kPixel24BGR = MKTAG('2', '4', 'B', 'G'),
	kPixel32BGRA = MKTAG('B', 'G', 'R', 'A'),
	kPixel32ABGR = MKTAG('A', 'B', 'G', 'R'),
	kPixel32RGBA = MKTAG('R', 'G', 'B', 'A'),
	kPixel32Cmyk = MKTAG('c', 'm', 'y', 'k'),
	kPixelYuvs = MKTAG('y', 'u', 'v', 's'),
	kPixelYuvu = MKTAG('y', 'u', 'v', 'u'),
	kPixel2vuy = MKTAG('2', 'v', 'u', 'y'),
	kPixelYvu9 = MKTAG('Y', 'V', 'U', '9'),
	kPixelUyvy = MKTAG('U', 'Y', 'V', 'Y')
};

/**
 * The ScummVM pixel format of an ICM pixel format tag, for the tags that map
 * to one (all the direct RGB tags and the indexed ones as CLUT8). The planar
 * and packed YUV tags have no such format.
 *
 * @return false for a tag that has none
 */
bool pixelFormatOfTag(PixelFormatTag tag, Graphics::PixelFormat &format);

/**
 * The tag that names a surface to a codec: the depth of an indexed surface
 * (CLUT8 holds the data of 1, 2, 4 and 8 bits), the host order words of the
 * 15 and 16 bit formats, and the byte order of the 24 and 32 bit ones.
 *
 * @param indexedBits  The bits of the data of an indexed surface; 0 for 8.
 * @return the tag, 0 for a format that no tag names
 */
QuickTime::OSType pixelFormatTagOf(const Graphics::PixelFormat &format, uint indexedBits);

/**
 * The bits per pixel of a pixel format that the release knows: 3.0 knows 'cmyk'
 * and not '2vuy' and '5551', 4.1.2 and 5.02 the other way round.
 *
 * @param tag  A PixelFormatTag or the depth of a classic format.
 * @return the depth, 0 for a format that is not registered
 */
uint pixelFormatDepth(QuickTime::OSType tag, QuickTime::Version version);

/**
 * The formats that a codec lists for a depth of RGB output and its preferred
 * format, in the order the codecs of QuickTime list them: the preferred one
 * first, then the others of the family.
 *
 * @param bitsPerPixel  8, 16, 24 or 32.
 * @param preferred     The format of the destination, 0 for none.
 * @param list          The formats are appended.
 */
void buildRgbFormatList(uint bitsPerPixel, QuickTime::OSType preferred, Common::Array<QuickTime::OSType> &list);

/**
 * The bits of the capabilities that a codec reports.
 */
enum IcmCapability {
	kIcmCanScale = 1 << 0,            // The codec scales by itself: the matrix is given to it.
	kIcmCanMask = 1 << 1,             // It honours a mask region.
	kIcmCanMatte = 1 << 2,            // It honours a matte.
	kIcmCanTransform = 1 << 3,        // It handles any matrix, not only scales.
	kIcmCanTransferMode = 1 << 4,     // It honours the transfer mode.
	kIcmCanClipRectangular = 1 << 8,  // It clips to a mask that is a rectangle.
	kIcmCanRemapColor = 1 << 9,       // It writes indices that are not the ones of the destination palette.
	kIcmCanSrcExtract = 1 << 11,      // It decodes only the part of the image that the source rectangle names.
	kIcmCanAsync = 1 << 13,           // It may finish a frame later.
	kIcmCanShift = 1 << 15,           // It writes at any pixel position of a destination.
	kIcmCanAsyncWhen = 1 << 16,       // It may show a frame at a time that it is given.
	kIcmWantsRegionMask = 1 << 20,
	kIcmWantsDestinationPixels = 1 << 22,
	kIcmWantsSpecialScaling = 1 << 23,
	kIcmSequenceSensitive = 1 << 26,  // Frames must be decoded in order.
	kIcmRequiresOffscreen = 1 << 27
};

/**
 * The reasons that a call of a codec names: why the codec is being asked again,
 * so that it keeps what it can.
 */
enum IcmCondition {
	kConditionFirstBand = 1 << 0,
	kConditionLastBand = 1 << 1,
	kConditionFirstFrame = 1 << 2,
	kConditionNewDepth = 1 << 3,
	kConditionNewTransform = 1 << 4,
	kConditionNewSourceRect = 1 << 5,
	kConditionNewMask = 1 << 6,
	kConditionNewMatte = 1 << 7,
	kConditionNewTransferMode = 1 << 8,
	kConditionNewClut = 1 << 9,
	kConditionNewAccuracy = 1 << 10,
	kConditionNewDestination = 1 << 11,
	kConditionAll = 0xFFF,
	kConditionCatchUp = 1 << 14,  // The frame only brings the codec up to date for a later one.
	kConditionNewImageBuffer = 1 << 16  // The picture of the codec is made for this frame: everything that it draws with is new.
};

/**
 * The flags of the call that decompresses a frame. The ICM acts on the first
 * five of them; the codec is given all of them.
 */
enum IcmFrameFlag {
	kFrameUseImageBuffer = 1 << 0,      // Decode into the picture of the codec and draw that.
	kFrameUseScreenBuffer = 1 << 1,     // As above: the picture of the codec is the one that is drawn from.
	kFrameNoScreenUpdate = 1 << 3,      // Decode without drawing: the frame only builds the state of the next one.
	kFrameDontOffscreen = 1 << 5,       // The codec must draw into the destination itself.
	kFrameOnlyScreenUpdate = 1 << 8,    // The pixels are decoded already: draw them again.
	kFrameNotKey = 1 << 9,              // The frame is not a key frame.
	kFrameKeepImageBuffer = 1 << 10,    // The codec keeps the picture that it has instead of taking a new one.
	kFrameCatchUp = 1 << 12,            // The frame is decoded only to bring the codec up to date for a later one.
	kFrameSupportDisable = 1 << 13,
	kFrameReenable = 1 << 14
};

/**
 * What a codec answers when it is asked how it wants to be called: its
 * capabilities and the list of destination pixel formats that it can write.
 */
struct CodecWants {
	uint32 flags;                                  // IcmCapability bits.
	uint16 wantedPixelSize;                        // The depth the codec decodes to when it has no list; 0 for any.
	uint16 extendWidth;                            // Width and height are extended to a multiple of these.
	uint16 extendHeight;
	uint16 bandMin;                                // The fewest rows of a band.
	uint16 bandInc;                                // Bands grow in steps of this many rows.
	Common::Array<QuickTime::OSType> pixelFormats; // The PixelFormatTag values it can write, best first; empty: wantedPixelSize.
	bool keyFrameToRebuild;                        // 4.1.2 and 5.02: a frame that is not a key frame is refused when it would make the picture again.

	CodecWants() : flags(0), wantedPixelSize(0), extendWidth(1), extendHeight(1), bandMin(0), bandInc(0), keyFrameToRebuild(false) {}
};

/**
 * Where a codec tells how far it is with a frame; the ICM hands it to the
 * codec with the frame.
 */
class ProgressSink {
public:
	virtual ~ProgressSink() {}

	/**
	 * The share of the frame that is done.
	 *
	 * @param done   Rows or bytes done, in the units of total.
	 * @param total  The whole frame in the same units.
	 * @return false when the caller wants the frame abandoned
	 */
	virtual bool update(uint32 done, uint32 total) = 0;
};

/**
 * One frame as the ICM hands it to a codec: the parameters of the call in
 * typed form.
 */
struct IcmFrame {
	const QuickTime::SampleDescription *description; // The image description of the sample.
	const byte *data;                                // The compressed frame; 0 for a call that only configures.
	uint32 size;
	int32 frameNumber;
	uint32 sequenceId;
	uint32 conditions;                               // IcmCondition bits: first band, new transform, new mask...
	uint32 callerFlags;                              // IcmFrameFlag bits of the call.
	uint32 accuracy;
	Common::Rect sourceRect;                         // The part of the image that is wanted.
	Common::Rect destinationRect;                    // Where it goes, for the matrices that only scale and move.
	Common::Point destinationOrigin;                 // The place in the surface of the first pixel of the destination.
	int32 destinationColumn;                         // The column of the surface that the first pixel of a buffer takes when it is drawn, for the codecs whose pattern follows the memory.
	Common::Rect visibleRect;                        // What destinationRect shows of the destination, for a codec that clips by itself; empty for all.
	QuickTime::Matrix matrix;
	GraphicsMode mode;
	const QuickTime::Region *mask;                   // 0 for none.
	Graphics::Surface *destination;                  // Where to write, its first pixel being the corner of the image; 0 to decode without drawing.
	PixelFormatTag destinationFormat;
	PixelFormatTag displayFormat;                    // The format of the surface that the sequence draws into, whatever the codec writes.
	const byte *palette;                             // The colour table of an indexed destination, red green blue bytes.
	uint paletteSize;
	int32 startLine;                                 // The rows of the band, stopLine being one past the last.
	int32 stopLine;
	ProgressSink *progress;                          // Where to report the progress; 0 for nowhere.
	EffectContext *effect;                           // The sources and the time of a frame of an effect; 0 for any other codec.
	bool toImageBuffer;                              // The destination is the codec's buffer at the scale of the image; the matrix is for the blit after it.
	bool offscreen;                                  // The destination is the picture of a track that gives it to others, not a window.

	IcmFrame() : description(nullptr), data(nullptr), size(0), frameNumber(0), sequenceId(0), conditions(0), callerFlags(0), accuracy(0), destinationColumn(0), mask(nullptr),
		destination(nullptr), destinationFormat(kPixel32ARGB), displayFormat(kPixel32ARGB), palette(nullptr), paletteSize(0), startLine(0), stopLine(0), progress(nullptr),
		effect(nullptr), toImageBuffer(false), offscreen(false) {
		memset(&matrix, 0, sizeof(matrix));
	}
};

/** The parameter block of kImageCodecPreDecompress. */
struct ImageCodecPreDecompressParams {
	const IcmFrame *frame;
	CodecWants *wants;

	ImageCodecPreDecompressParams() : frame(nullptr), wants(nullptr) {}
};

/** The parameter block of kImageCodecBandDecompress. */
struct ImageCodecBandParams {
	const IcmFrame *frame;
	uint16 completion;   // The codecCompletion bits the codec answers.

	ImageCodecBandParams() : frame(nullptr), completion(0) {}
};

/** The parameter block of kImageCodecHitTestDataWithFlags. */
struct ImageCodecHitTestParams {
	int x;          // The point, in the coordinates of the image.
	int y;
	uint32 flags;   // The flags of the test: 8 says that the point is a click.
	bool hit;

	ImageCodecHitTestParams() : x(0), y(0), flags(0), hit(false) {}
};

/** The parameter block of kImageCodecIsImageDescriptionEquivalent. */
struct ImageCodecEquivalentParams {
	const QuickTime::SampleDescription *first;
	const QuickTime::SampleDescription *second;
	bool equivalent;

	ImageCodecEquivalentParams() : first(nullptr), second(nullptr), equivalent(false) {}
};

/**
 * The typed base of the image codec components, {'imdc', format, maker}.
 *
 * It decodes the selectors above and calls typed virtuals, so that a codec of
 * a game or a built-in one is written against C++ signatures; like the other
 * typed bases it answers CanDo from the selectors that it decodes. One object
 * serves every instance of the codec: what a sequence keeps (the previous
 * frame of a temporal codec) belongs to the instance and is found through
 * Component::storage. QuickTime::ImageCodecComponent of codecs/ is a sketch
 * of the same idea and is not used.
 */
class ImageCodec : public QuickTime::Component {
public:
	/**
	 * Answer the codec information: the speed class that ranks it, its flags,
	 * its name.
	 */
	virtual QuickTime::ComponentResult getCodecInfo(QuickTime::ComponentInstance *instance, QuickTime::CodecInfo &info) = 0;

	/**
	 * Tell what the codec wants for a frame. Called when a
	 * sequence starts and whenever its destination, matrix or mask changes.
	 */
	virtual QuickTime::ComponentResult preDecompress(QuickTime::ComponentInstance *instance, const IcmFrame &frame, CodecWants &wants) = 0;

	/**
	 * Decode the rows [startLine, stopLine) of a frame into the destination. A
	 * codec that does not work in bands decodes the frame on the first call and
	 * serves the rows from it.
	 *
	 * @return kNoErr, kCodecBadDataErr for a damaged frame (the previous image
	 *         stays), or another codec error
	 */
	virtual QuickTime::ComponentResult bandDecompress(QuickTime::ComponentInstance *instance, const IcmFrame &frame, uint16 &completion) = 0;

	/**
	 * Forget the previous frame: the next frame is not a delta of what was
	 * decoded.
	 */
	virtual QuickTime::ComponentResult flush(QuickTime::ComponentInstance *instance) { return QuickTime::kNoErr; }

	/**
	 * Whether the codec still works on a frame; the ICM waits until it does
	 * not.
	 */
	virtual QuickTime::ComponentResult busy(QuickTime::ComponentInstance *instance) { return QuickTime::kNoErr; }

	/**
	 * Test a point of the image, which a codec that reacts to a click answers for the flags of the
	 * test; kBadComponentSelector for a codec that leaves it to the picture.
	 */
	virtual QuickTime::ComponentResult hitTestData(QuickTime::ComponentInstance *instance, int x, int y, uint32 hitFlags, bool &hit) {
		return QuickTime::kBadComponentSelector;
	}

	/**
	 * Whether the same codec instance decodes the samples of two descriptions.
	 */
	virtual bool isDescriptionEquivalent(QuickTime::ComponentInstance *instance, const QuickTime::SampleDescription &first,
		const QuickTime::SampleDescription &second);

	bool canDo(int16 selector) const override;
	QuickTime::ComponentResult dispatch(QuickTime::ComponentInstance *instance, int16 selector, void *params) override;
};

/**
 * The shim that makes a codec adapter of codecs/ a modern codec: the
 * component {'imdc', fourcc, maker} that translates the selectors above into
 * the calls of QuickTime::CodecAdapter (the legacy 'dcmp' protocol, the same
 * decoder, the same profile).
 *
 * The adapter is registered in a manager of the shim's own, so that its
 * per-instance state binds to the shim's instances; no component of the
 * 'dcmp' type ever shows in the runtime. The shim asks for raw output: the
 * decoder writes the format of its profile (a tag of PixelFormatTag) and the
 * ICM converts and dithers to the destination.
 */
class CodecShim : public ImageCodec {
public:
	/**
	 * @param profile  The profile of the codec; copied.
	 * @param factory  Makes the decoder of each instance.
	 */
	CodecShim(const QuickTime::CodecProfile &profile, QuickTime::CodecFactory factory, QuickTime::Version version);
	~CodecShim() override;

	QuickTime::ComponentResult open(QuickTime::ComponentInstance *instance) override;
	void close(QuickTime::ComponentInstance *instance) override;
	QuickTime::ComponentResult getCodecInfo(QuickTime::ComponentInstance *instance, QuickTime::CodecInfo &info) override;
	QuickTime::ComponentResult preDecompress(QuickTime::ComponentInstance *instance, const IcmFrame &frame, CodecWants &wants) override;
	QuickTime::ComponentResult bandDecompress(QuickTime::ComponentInstance *instance, const IcmFrame &frame, uint16 &completion) override;
	QuickTime::ComponentResult flush(QuickTime::ComponentInstance *instance) override;
	bool isDescriptionEquivalent(QuickTime::ComponentInstance *instance, const QuickTime::SampleDescription &first,
		const QuickTime::SampleDescription &second) override;

private:
	struct Instance;

	Instance *instanceOf(QuickTime::ComponentInstance *instance) const;
	QuickTime::ComponentResult decodeRpza32(Instance *shim, const IcmFrame &frame) const;
	const IndexedDevice &deviceOf(Instance *shim, const IcmFrame &frame) const;

	QuickTime::CodecProfile _profile;
	QuickTime::Version _version;
	Common::ScopedPtr<QuickTimeModern::ComponentManager> _inner;
	QuickTime::ComponentID _adapter;
};

/**
 * Register the decoders of codecs/, each behind a CodecShim. A codec that a
 * release added (Sorenson Video 3 in 5.02, Indeo 3 in 4.1.2) is registered
 * only when the capabilities of the release say so.
 *
 * @param manager  The manager; it owns the shims.
 * @return how many codecs were registered
 */
uint registerModernCodecs(QuickTime::ComponentManager &manager, QuickTime::Version version, const ModernCapabilities &capabilities);

/**
 * Register the decoders that every release has, as for a release with no
 * capability bit set.
 */
uint registerModernCodecs(QuickTime::ComponentManager &manager, QuickTime::Version version);

/**
 * Register a codec of codecs/ for the modern engine: the component
 * {'imdc', profile.fourcc, manufacturer} with a CodecShim around a
 * CodecAdapter. The manager owns the shim.
 *
 * @return the id, 0 when the manager refuses it
 */
QuickTime::ComponentID registerModernCodec(QuickTime::ComponentManager &manager, QuickTime::Version version, const QuickTime::CodecProfile &profile,
	QuickTime::CodecFactory factory, QuickTime::OSType manufacturer);

/**
 * The speed class and the flags that a codec reported, with what the ICM keeps
 * of it for the ranking.
 */
struct CodecCandidate {
	QuickTime::ComponentID component;
	QuickTime::CodecInfo info;
	uint32 componentFlags; // The flags of the component description.
	uint32 score;          // decompressionSpeed: the lowest wins.
	bool rejected;         // A sequence found that it cannot use it: it is skipped until the list is reset.

	CodecCandidate() : component(0), componentFlags(0), score(0), rejected(false) {}
};

enum SelectionFlag {
	kSelectResetRejected = 2    // The codecs that were rejected are candidates again.
};

/**
 * Where a sequence draws and how.
 */
struct IcmDestination {
	Graphics::Surface *surface;  // The picture to draw into.
	Common::Rect rect;           // The coordinates of the first pixel of the surface: the area of the movie that the surface covers.
	const byte *palette;         // The colour table of an indexed surface; 0 otherwise.
	uint paletteSize;
	uint8 depth;                 // The bits of the data of an indexed surface (1, 2, 4 or 8); 0 for the depth of the format.
	bool offscreen;              // The surface is the picture of a track that gives it to others, not a window.
	bool plain32;                // The 32 bit pixels are of the plain 32 bit format, alpha first in memory, which the converters read as a word with alpha in the low byte.

	IcmDestination() : surface(nullptr), palette(nullptr), paletteSize(0), depth(0), offscreen(false), plain32(false) {}
};

/**
 * What a sequence draws with from its first frame: the codec is asked what it
 * wants once, with all of it.
 */
struct SequenceSetup {
	QuickTime::Matrix matrix;       // From the image to the destination.
	const QuickTime::Region *mask;  // The region that may change; 0 for all. The sequence keeps the pointer.
	const Matte *matte;             // 0 for none.
	GraphicsMode mode;
	const byte *data;               // The data of the first frame, which the codec is shown when it is asked; 0 for none.
	uint32 dataSize;

	SequenceSetup() : mask(nullptr), matte(nullptr), data(nullptr), dataSize(0) {
		matrixIdentity(matrix);
	}
};

/**
 * The bits that a codec adds to the completion of a frame to say that its
 * picture changes by itself.
 */
enum IcmCompletion {
	kCompletionUpdateOnNextIdle = 1 << 9,     // The picture is drawn again at the next idle.
	kCompletionUpdateOnTimeChange = 1 << 12   // The picture is drawn again when the time of the movie changes.
};

/** What a frame did (the out flags of CDSequenceDecompressFrame). */
struct FrameOutcome {
	bool drew;              // Pixels of the destination changed.
	bool dropped;           // The codec chose to drop the frame (codecCompletionDropped).
	bool usedImageBuffer;   // The frame went through the picture of the codec (the intermediate path).
	uint16 completion;
	Common::Rect changed;   // The part of the destination surface that was drawn, in its pixels.

	FrameOutcome() : drew(false), dropped(false), usedImageBuffer(false), completion(0) {}
};

/**
 * What a caller can ask to be told about the frames of a sequence: that a
 * frame is finished and how far it is.
 */
class FrameObserver {
public:
	virtual ~FrameObserver() {}

	/**
	 * A frame is finished: its pixels are in the destination (a codec that is
	 * not asynchronous finishes before the call returns).
	 *
	 * @param completion  The codecCompletion bits: source and destination are
	 *                    free.
	 */
	virtual void frameCompleted(QuickTime::ComponentResult result, uint16 completion) {}

	/**
	 * The share of a frame that is done.
	 *
	 * @param done   Rows done.
	 * @param total  Rows of the frame.
	 * @return false to abandon the frame
	 */
	virtual bool frameProgress(uint32 done, uint32 total) { return true; }
};

/**
 * The time at which a frame is to appear: only a codec that can show a frame at
 * a time takes it.
 */
struct FrameTime {
	int64 value;                    // When, in the time scale of the time base.
	QuickTime::TimeScale scale;
	QuickTime::TimeValue duration;
	QuickTime::Fixed rate;

	FrameTime() : value(0), scale(0), duration(0), rate(0x10000) {}
};

class ImageCodecManager;

/**
 * An open decompression sequence: a codec instance, the description it was
 * begun with and the destination, matrix, mask and mode that frames draw
 * with (the ICM state that DecompressSequenceBegin made).
 *
 * decompressFrame() takes the compressed bytes of a sample and draws it. The
 * path depends on the codec and the destination, and is decided when the
 * sequence starts and again whenever one of them changes:
 *  - direct: the codec writes a pixel format the destination has, at the size
 *    that the matrix gives (a matrix that only moves, or that scales when the
 *    codec can scale): the codec draws into the destination;
 *  - intermediate: the codec decodes to a layer of its own at the size of the
 *    image, in the first pixel format of its list that the ICM can convert, and
 *    the transfer kernels draw that layer into the destination through the
 *    matrix, the mask and the mode. A matrix that scales is applied with the
 *    stepping that QuickTime's own copy uses, any other matrix by mapping the
 *    pixels back.
 * Frames of a temporal codec depend on the ones before: the sequence keeps the
 * state in the codec instance and flush() makes the next frame stand alone.
 */
class DecompressionSequence {
public:
	/** Which of the two ways a frame reaches the destination. */
	enum Path {
		kPathDirect,
		kPathIntermediate
	};

	~DecompressionSequence();

	/**
	 * The bit of the format flags of a codec that says that its frames depend
	 * on the ones before.
	 */
	static const uint32 kFormatTemporal = 1 << 13;

	/**
	 * The description the sequence was begun with, or the one that a transcoder made of it when no
	 * codec decodes its format.
	 */
	const QuickTime::SampleDescription &description() const { return *_description; }

	/** The codec that was chosen. */
	QuickTime::ComponentID codec() const { return _codec.component; }

	/**
	 * The compositor that draws what the codec decodes into a layer of its own.
	 */
	Compositor &compositor() const { return _compositor; }

	/** The number that names the sequence to the codec. */
	uint32 sequenceId() const { return _sequenceId; }

	/** The number of the next frame of the sequence, counted from 0. */
	int32 frameNumber() const { return _frameNumber; }

	/** Whether the frames of the codec depend on the ones before them. */
	bool isTemporal() const { return (_codec.info.formatFlags & kFormatTemporal) != 0; }

	/** Whether the codec wants its frames in order (kIcmSequenceSensitive). */
	bool isSequenceSensitive() const { return (_wants.flags & kIcmSequenceSensitive) != 0; }

	/**
	 * Whether a frame that is not a key frame cannot make the picture of the
	 * sequence again (CodecWants::keyFrameToRebuild).
	 */
	bool needsKeyFrameToRebuild() const { return _wants.keyFrameToRebuild; }

	/**
	 * Whether a frame with these flags is decoded straight into the
	 * destination.
	 */
	bool decodesDirect(uint32 frameFlags) const;


	/**
	 * The picture of the sequence is made again by the next frame: the image
	 * buffer is new and the codec is told that all that it draws with is new
	 * (the intermediate sequence of the original is taken down).
	 */
	void rebuild();

	Path path() const { return _path; }

	/**
	 * The pixel format that the codec writes in the present path: the one of
	 * the destination in the direct path, the first usable of its list in the
	 * intermediate one.
	 */
	QuickTime::OSType decodeFormat() const { return _decodeFormat; }

	/**
	 * What the codec answered at the last negotiation, with the list of its
	 * pixel formats sorted by the speed of their conversion.
	 */
	const CodecWants &wants() const { return _wants; }

	/** Draw into another place; the codec is asked again what it wants. */
	QuickTime::ComponentResult setDestination(const IcmDestination &destination);

	/** Set the matrix that takes the image to the destination. */
	QuickTime::ComponentResult setMatrix(const QuickTime::Matrix &matrix);

	/** Set the mask region; 0 clears it. */
	QuickTime::ComponentResult setMask(const QuickTime::Region *mask);

	/** Set the matte of the track; 0 clears it. */
	QuickTime::ComponentResult setMatte(const Matte *matte);

	QuickTime::ComponentResult setTransferMode(const GraphicsMode &mode);

	/**
	 * Let the codec test a point of the image, in the coordinates of the image. The answer is in
	 * hit when the result is kNoErr; kBadComponentSelector for a codec that does not test it.
	 */
	QuickTime::ComponentResult hitTestData(int x, int y, uint32 hitFlags, bool &hit);

	/**
	 * Set the part of the image that is drawn; an empty
	 * rectangle is the whole image.
	 */
	QuickTime::ComponentResult setSourceRect(const Common::Rect &rect);

	/**
	 * Draw the columns and rows that the codec decodes beyond the edges of the image as well, up to
	 * what it asked to be given room for. The destination is as big as the whole picture then.
	 *
	 * @param columns  How many columns past the right edge.
	 * @param rows     How many rows past the bottom edge.
	 */
	void setPictureExtension(uint16 columns, uint16 rows);

	/**
	 * The columns and rows past the edges of the image that the codec asked for
	 * room to decode into.
	 */
	void codecExtension(uint16 &columns, uint16 &rows) const;

	/**
	 * Set the accuracy of the decode, from 0 to 1024; a sequence starts with 512,
	 * which is normal. Codecs that decode in more than one way take the faster
	 * one up to it.
	 */
	void setAccuracy(uint32 accuracy);

	/**
	 * The codecs that the user prefers, in order, for the releases that honour
	 * them (kCapUserPreferredCodecs); the next negotiation takes them into
	 * account.
	 */
	void setPreferredCodecs(const Common::Array<QuickTime::ComponentID> &codecs);

	/** Tell the sequence who wants to hear of the completion and progress. */
	void setObserver(FrameObserver *observer) { _observer = observer; }

	/**
	 * Whether the codec of the sequence is an effect: its frames are made of the
	 * pictures of other tracks.
	 */
	bool isEffect() const;

	/**
	 * Whether the codec does the transfer mode itself, blending into a buffer that holds the
	 * picture under it, which is then copied as it is.
	 */
	bool appliesModeItself() const;

	/**
	 * Give the codec of an effect the sources and the time of the frames that
	 * follow; the context must outlive the frames.
	 */
	void setEffectContext(EffectContext *effect) { _effect = effect; }

	/**
	 * Decompress a frame.
	 *
	 * @param data     The compressed bytes of the sample.
	 * @param flags    IcmFrameFlag bits.
	 * @return kNoErr, kCodecBadDataErr (the destination keeps the previous
	 *         image), kCodecNothingToBlitErr (the frame changed nothing that is
	 *         visible; callers treat it as success), or another error
	 */
	QuickTime::ComponentResult decompressFrame(const byte *data, uint32 size, uint32 flags, FrameOutcome &outcome);

	/**
	 * Decompress a frame of a numbered sequence of frames, as the video handler
	 * does: the number is the one that the codec is given, and the sequence goes
	 * on counting from it.
	 *
	 * @param frameNumber  The number of the frame; 0 leaves the count of the
	 *                     sequence as it is.
	 */
	QuickTime::ComponentResult decompressFrame(const byte *data, uint32 size, uint32 flags, int32 frameNumber, FrameOutcome &outcome);

	/**
	 * Decompress a frame that is to appear at a given time.
	 *
	 * @param when  The time. Only a codec that shows frames at a time takes
	 *              it; the others answer kCodecCantWhenErr.
	 */
	QuickTime::ComponentResult decompressFrame(const byte *data, uint32 size, uint32 flags, const FrameTime &when, FrameOutcome &outcome);

	/** Make the next frame stand alone: after a seek or a change of rate. */
	QuickTime::ComponentResult flush();

	/**
	 * Whether another description can use this sequence: the same codec, size,
	 * depth and colour table.
	 */
	bool isEquivalent(const QuickTime::SampleDescription &other);

private:
	friend class ImageCodecManager;

	class Progress;

	DecompressionSequence(ImageCodecManager &manager, Compositor &compositor, const QuickTime::SampleDescription &description);

	QuickTime::ComponentResult start(const IcmDestination &destination, const SequenceSetup &setup, QuickTime::ComponentID explicitCodec);
	QuickTime::ComponentResult findCandidates();
	QuickTime::ComponentResult transcodeDescription(QuickTime::ComponentResult missing);
	void endTranscode();
	QuickTime::ComponentResult decompressSample(const byte *data, uint32 size, uint32 flags, int32 frameNumber, FrameOutcome &outcome);
	QuickTime::ComponentResult openCandidate(const CodecCandidate &candidate);
	QuickTime::ComponentResult negotiate(uint32 conditions, uint32 callerFlags, const byte *data, uint32 size);
	QuickTime::ComponentResult negotiateWith(CodecCandidate &candidate, uint32 conditions, uint32 callerFlags, const byte *data, uint32 size);
	bool decide();
	bool goesDirect(uint32 frameFlags, int &matched) const;
	/**
	 * Whether the buffer of the codec has the size of the picture on the
	 * destination: a codec that handles any matrix draws it there.
	 */
	bool buffersAtTarget() const { return (_wants.flags & kIcmCanTransform) != 0; }

	/**
	 * Whether the codec draws a turned or skewed picture itself; what it draws is shown through the
	 * outline of the corners of the picture.
	 */
	bool turnsPicture() const { return buffersAtTarget() && QuickTime::matrixType(_matrix) >= QuickTime::kMatrixRotate; }
	QuickTime::ComponentResult ensureLayer();
	uint32 formatOfPicture() const;
	QuickTime::ComponentResult decodeDirect(const byte *data, uint32 size, uint32 flags, Progress &progress, FrameOutcome &outcome);
	QuickTime::ComponentResult decodeIntermediate(const byte *data, uint32 size, uint32 flags, Progress &progress, FrameOutcome &outcome);
	QuickTime::ComponentResult drawLayer(FrameOutcome &outcome);
	void copyDestinationToLayer();
	QuickTime::ComponentResult callCodec(const IcmFrame &frame, uint16 &completion);
	QuickTime::OSType destinationTag() const;
	Common::Rect imageRect() const;
	Common::Rect wantedRect() const;
	Common::Rect dispatchRect() const;
	Common::Rect pictureRect() const;
	Common::Rect landingRect(const Common::Rect &wanted) const;
	void fillFrame(IcmFrame &frame, uint32 conditions) const;
	const QuickTime::Region *codecMask() const;
	void releaseLayer();
	void invalidate(uint32 conditions);
	void closeCodec();

	ImageCodecManager &_manager;
	Compositor &_compositor;
	const QuickTime::SampleDescription *_description;
	const QuickTime::SampleDescription *_source;   // The description that the sequence was begun with; the same as _description unless the frames are transcoded.
	QuickTime::SampleDescription _expanded;        // The description of the transcoded frames.
	QuickTime::ComponentInstance *_transcoder;     // The transcoder of the frames, or 0.
	Common::Array<CodecCandidate> _candidates;
	CodecCandidate _codec;
	QuickTime::ComponentID _explicitCodec;
	Common::Array<QuickTime::ComponentID> _preferred;
	QuickTime::ComponentInstance *_instance;
	IcmDestination _destination;
	QuickTime::Matrix _matrix;
	Common::Rect _sourceRect;
	uint16 _extraColumns;    // The columns and rows past the image that are drawn with it.
	uint16 _extraRows;
	const QuickTime::Region *_mask;
	mutable QuickTime::Region _cutMask;
	const Matte *_matte;
	GraphicsMode _mode;
	uint32 _accuracy;
	CodecWants _wants;
	Common::Array<QuickTime::OSType> _formats;
	QuickTime::OSType _decodeFormat;
	QuickTime::OSType _bufferFormat;   // The first format of the list that the ICM converts; 0 when there is none.
	QuickTime::OSType _layerFormat;
	uint _layerColors;
	Path _path;
	uint32 _sequenceId;
	int32 _frameNumber;
	uint32 _pending;                   // The IcmCondition bits that the next call of the codec reports.
	bool _negotiated;
	bool _hasDecoded;
	uint32 _newBuffer;                 // The conditions that the frame in hand adds because it makes the picture of the codec.
	bool _layerValid;                  // The layer holds a decoded picture.
	bool _lastDirect;                  // The last frame was decoded straight into the destination.
	Layer *_layer;                     // The picture of the intermediate path, owned by the compositor.
	FrameObserver *_observer;
	EffectContext *_effect;
};

/**
 * The image compression manager of the modern engine: the choice of the
 * codec, the sequences that decompress with it, and the decoding of mattes.
 *
 * Choosing the codec is not the negotiation of the legacy engine: the
 * candidates are the components {'imdc', format} in registry order that answer
 * GetCodecInfo; the one with the lowest decompressionSpeed
 * wins and, of equal speeds, the first; a candidate whose flags share no bit
 * with the ones that the caller asks for, or that a sequence rejected, is
 * passed over; with the capability kCapUserPreferredCodecs the codecs the user
 * prefers, in their order, beat the fastest. The list is made again when a
 * component of the type is registered or captured (the manager's seed
 * changes).
 */
class ImageCodecManager {
public:
	/**
	 * @param components  The component manager the codecs are registered in.
	 */
	ImageCodecManager(QuickTime::ComponentManager &components, QuickTime::Version version, const ModernCapabilities &capabilities);
	~ImageCodecManager();

	QuickTime::ComponentManager &components() { return _components; }
	QuickTime::Version version() const { return _version; }
	const ModernCapabilities &capabilities() const { return _capabilities; }

	/**
	 * Choose the codec of a format.
	 *
	 * @param format         The compressor fourcc of the image description.
	 * @param requiredFlags  A component qualifies when its flags have at least
	 *                       one of these bits; 0 for any component.
	 * @param candidate      Receives the winner.
	 * @return kNoErr, or kNoCodecErr when nothing qualifies
	 */
	QuickTime::ComponentResult selectCodec(QuickTime::OSType format, uint32 requiredFlags, CodecCandidate &candidate);

	/**
	 * Make the list of the candidates of a format: the components
	 * {'imdc', format} in registry order that answer GetCodecInfo.
	 *
	 * @param format  The compressor fourcc of the image description.
	 * @param list    Receives the candidates; what it held is dropped.
	 * @return kNoErr, or kNoCodecErr when the list is empty
	 */
	QuickTime::ComponentResult buildCandidates(QuickTime::OSType format, Common::Array<CodecCandidate> &list);

	/**
	 * Whether a format is an effect: the codecs of the format make their pictures from
	 * other tracks.
	 */
	bool isEffectFormat(QuickTime::OSType format);

	/**
	 * Open the transcoder that makes a description that no codec decodes into one that a codec
	 * does.
	 *
	 * @param source       The description of the frames.
	 * @param destination  The format of the new description; 0 for the first format that a transcoder
	 *                     of the source makes and that a codec decodes.
	 * @param transcoder   Receives the instance, which the caller flushes and closes.
	 * @param expanded     Receives the new description.
	 * @param data         The first frame, or 0.
	 * @return kNoErr, kCantFindHandler when there is no such transcoder, kCantOpenHandler when none
	 *         opens, or the answer of the transcoder
	 */
	QuickTime::ComponentResult beginTranscode(const QuickTime::SampleDescription &source, QuickTime::OSType destination, QuickTime::ComponentInstance *&transcoder,
		QuickTime::SampleDescription &expanded, const byte *data, uint32 size);

	/**
	 * Whether a codec of a format has one of the bits of the format flags that
	 * it reports.
	 */
	bool formatHasFlag(QuickTime::OSType format, uint32 flag);

	/**
	 * Choose among the candidates of a list that keeps its state from one call
	 * to the next, which is how a sequence passes over the codecs that it
	 * rejected.
	 *
	 * @param list            The candidates of buildCandidates().
	 * @param requiredFlags   As selectCodec().
	 * @param selectionFlags  SelectionFlag bits.
	 * @param preferred       The codecs the user prefers, in order; they count
	 *                        for the releases with kCapUserPreferredCodecs.
	 * @param winner          Receives the index into the list.
	 * @return kNoErr, or kNoCodecErr when nothing qualifies
	 */
	QuickTime::ComponentResult selectFromList(Common::Array<CodecCandidate> &list, uint32 requiredFlags, uint selectionFlags,
		const Common::Array<QuickTime::ComponentID> &preferred, uint &winner);

	/**
	 * Begin a sequence.
	 *
	 * Selects the codec, opens it, asks it what it wants and sets the path. A
	 * description that no codec can decode is an error, not a sequence.
	 *
	 * @param description  The sample description of the video track; it must
	 *                     outlive the sequence.
	 * @param compositor   The compositor that draws what a codec decoded into
	 *                     a layer of its own (the intermediate path); the movie's
	 *                     own, and it must outlive the sequence.
	 * @param error        Receives kNoErr or the reason.
	 * @return the sequence, owned by the caller; 0 on an error
	 */
	DecompressionSequence *beginSequence(const QuickTime::SampleDescription &description, const IcmDestination &destination, Compositor &compositor,
		QuickTime::ComponentResult &error);

	/**
	 * Begin a sequence that draws with a matrix, a mask, a matte and a graphics
	 * mode from its first frame: the codec is asked what it wants once, with
	 * all of them.
	 */
	DecompressionSequence *beginSequence(const QuickTime::SampleDescription &description, const IcmDestination &destination, Compositor &compositor,
		const SequenceSetup &setup, QuickTime::ComponentResult &error);

	/**
	 * Begin a sequence with the codec that the caller names, whatever the
	 * ranking says.
	 *
	 * @param codec  A component {'imdc', format}; 0 selects as the other
	 *               overload does.
	 */
	DecompressionSequence *beginSequence(const QuickTime::SampleDescription &description, const IcmDestination &destination, Compositor &compositor,
		QuickTime::ComponentID codec, QuickTime::ComponentResult &error);

	/**
	 * Decode the matte of a track.
	 *
	 * @param atom   The content of the 'matt' atom: an image description and the
	 *               compressed picture.
	 * @param matte  Receives the alpha plane.
	 * @return kNoErr, or the error of the codec
	 */
	QuickTime::ComponentResult decodeMatte(const Common::Array<byte> &atom, Matte &matte);

private:
	QuickTime::ComponentManager &_components;
	QuickTime::Version _version;
	ModernCapabilities _capabilities;
};

} // End of namespace QuickTimeModern

#endif
