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

/** The type of the codec components of the modern engine ('imdc'). */
static const QuickTime::OSType kImageCodecComponentType = MKTAG('i', 'm', 'd', 'c');

/**
 * The selectors of the image codec components that the ICM calls
 * (ImageCodec.h of the SDK); the standard selectors are below zero.
 */
enum ImageCodecSelector {
	kImageCodecGetCodecInfo = 0x0000,       // params: QuickTime::CodecInfo *
	kImageCodecPreDecompress = 0x0005,      // params: ImageCodecPreDecompressParams *
	kImageCodecBandDecompress = 0x0006,     // params: ImageCodecBandParams *
	kImageCodecBusy = 0x0007,               // no params
	kImageCodecFlush = 0x000E,              // no params: the next frame is a key frame or a seek
	kImageCodecIsImageDescriptionEquivalent = 0x0010, // params: ImageCodecEquivalentParams *
	kImageCodecSetTimeBase = 0x0017,        // params: the time base of the sequence
	kImageCodecFlushFrame = 0x0019          // params: the index of the frame
};

/**
 * The pixel formats that codecs and the ICM name (QuickDraw.h of the SDK): the
 * depth for the indexed and the classic big endian formats, a four character
 * code for the others.
 */
enum PixelFormatTag {
	kPixel1Mono = 0x00000001,
	kPixel2Indexed = 0x00000002,
	kPixel4Indexed = 0x00000004,
	kPixel8Indexed = 0x00000008,
	kPixel16BE555 = 0x00000010,
	kPixel24RGB = 0x00000018,
	kPixel32ARGB = 0x00000020,
	kPixel2Gray = 0x00000022,
	kPixel4Gray = 0x00000024,
	kPixel8Gray = 0x00000028,
	kPixel16LE555 = MKTAG('L', '5', '5', '5'),
	kPixel16BE565 = MKTAG('B', '5', '6', '5'),
	kPixel16LE565 = MKTAG('L', '5', '6', '5'),
	kPixel24BGR = MKTAG('2', '4', 'B', 'G'),
	kPixel32BGRA = MKTAG('B', 'G', 'R', 'A'),
	kPixel32ABGR = MKTAG('A', 'B', 'G', 'R'),
	kPixel32RGBA = MKTAG('R', 'G', 'B', 'A'),
	kPixelYuvs = MKTAG('y', 'u', 'v', 's'),
	kPixelYuvu = MKTAG('y', 'u', 'v', 'u'),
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
 * The bits of the capabilities that a codec reports (codecCan... of the SDK).
 */
enum IcmCapability {
	kIcmCanScale = 1 << 0,            // The codec scales by itself: the matrix is given to it.
	kIcmCanMask = 1 << 1,             // It honours a mask region.
	kIcmCanMatte = 1 << 2,            // It honours a matte.
	kIcmCanTransform = 1 << 3,        // It handles any matrix, not only scales.
	kIcmCanTransferMode = 1 << 4,     // It honours the transfer mode.
	kIcmCanAsync = 1 << 13,           // It may finish a frame later.
	kIcmWantsRegionMask = 1 << 20,
	kIcmWantsDestinationPixels = 1 << 22,
	kIcmWantsSpecialScaling = 1 << 23,
	kIcmSequenceSensitive = 1 << 26,  // Frames must be decoded in order.
	kIcmRequiresOffscreen = 1 << 27
};

/**
 * What a codec answers to PreDecompress: how it wants to be called (the
 * CodecCapabilities of the original with the list of destination pixel
 * formats that came in QuickTime 2.5).
 */
struct CodecWants {
	uint32 flags;                                  // IcmCapability bits.
	uint16 wantedPixelSize;                        // The depth the codec decodes to when it has no list; 0 for any.
	uint16 extendWidth;                            // Width and height are extended to a multiple of these.
	uint16 extendHeight;
	uint16 bandMin;                                // The fewest rows of a band.
	uint16 bandInc;                                // Bands grow in steps of this many rows.
	Common::Array<QuickTime::OSType> pixelFormats; // The PixelFormatTag values it can write, best first; empty: wantedPixelSize.

	CodecWants() : flags(0), wantedPixelSize(0), extendWidth(1), extendHeight(1), bandMin(0), bandInc(0) {}
};

/**
 * One frame as the ICM hands it to a codec: the typed form of
 * CodecDecompressParams of the original.
 */
struct IcmFrame {
	const QuickTime::SampleDescription *description; // The image description of the sample.
	const byte *data;                                // The compressed frame; 0 for a call that only configures.
	uint32 size;
	int32 frameNumber;
	uint32 sequenceId;
	uint32 conditions;                               // codecCondition... bits: first band, new transform, new mask...
	uint32 callerFlags;                              // codecFlag... bits of the call.
	uint32 accuracy;
	Common::Rect sourceRect;                         // The part of the image that is wanted.
	Common::Rect destinationRect;                    // Where it goes, for the matrices that only scale and move.
	QuickTime::Matrix matrix;
	GraphicsMode mode;
	const QuickTime::Region *mask;                   // 0 for none.
	Graphics::Surface *destination;                  // Where to write; 0 to decode without drawing.
	PixelFormatTag destinationFormat;
	const byte *palette;                             // The colour table of an indexed destination, red green blue bytes.
	uint paletteSize;
	int32 startLine;                                 // The rows of the band, stopLine being one past the last.
	int32 stopLine;

	IcmFrame() : description(nullptr), data(nullptr), size(0), frameNumber(0), sequenceId(0), conditions(0), callerFlags(0), accuracy(0), mask(nullptr),
		destination(nullptr), destinationFormat(kPixel32ARGB), palette(nullptr), paletteSize(0), startLine(0), stopLine(0) {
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
	 * Tell what the codec wants for a frame (PreDecompress). Called when a
	 * sequence starts and whenever its destination, matrix or mask changes.
	 */
	virtual QuickTime::ComponentResult preDecompress(QuickTime::ComponentInstance *instance, const IcmFrame &frame, CodecWants &wants) = 0;

	/**
	 * Decode the rows [startLine, stopLine) of a frame into the destination
	 * (BandDecompress). A codec that does not work in bands decodes the frame
	 * on the first call and serves the rows from it.
	 *
	 * @return kNoErr, kCodecBadDataErr for a damaged frame (the previous image
	 *         stays), or another codec error
	 */
	virtual QuickTime::ComponentResult bandDecompress(QuickTime::ComponentInstance *instance, const IcmFrame &frame, uint16 &completion) = 0;

	/**
	 * Forget the previous frame: the next frame is not a delta of what was
	 * decoded (Flush).
	 */
	virtual QuickTime::ComponentResult flush(QuickTime::ComponentInstance *instance) { return QuickTime::kNoErr; }

	/**
	 * Whether the codec still works on a frame (Busy); the ICM waits until it
	 * does not.
	 */
	virtual QuickTime::ComponentResult busy(QuickTime::ComponentInstance *instance) { return QuickTime::kNoErr; }

	/**
	 * Whether two descriptions need no new sequence
	 * (IsImageDescriptionEquivalent).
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

private:
	QuickTime::CodecProfile _profile;
	Common::ScopedPtr<QuickTimeModern::ComponentManager> _inner;
	QuickTime::ComponentID _adapter;
};

/**
 * Register the decoders of codecs/ that exist so far, each behind a CodecShim:
 * Cinepak, RPZA, Animation, Graphics and Raw. The set grows with codecs/ (the
 * list of the release is a row of capabilities.cpp when it differs).
 *
 * @param manager  The manager; it owns the shims.
 * @param version  The release.
 * @return how many codecs were registered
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
	uint32 score;         // decompressionSpeed: the lowest wins.
	bool rejected;        // A sequence found that it cannot use it: it is skipped until the list is reset.

	CodecCandidate() : component(0), score(0), rejected(false) {}
};

/**
 * Where a sequence draws and how.
 */
struct IcmDestination {
	Graphics::Surface *surface;  // The picture to draw into.
	Common::Rect rect;           // The area of it that the image goes to (movie coordinates of the surface).
	const byte *palette;         // The colour table of an indexed surface; 0 otherwise.
	uint paletteSize;

	IcmDestination() : surface(nullptr), palette(nullptr), paletteSize(0) {}
};

/** What a frame did (the out flags of CDSequenceDecompressFrame). */
struct FrameOutcome {
	bool drew;        // Pixels of the destination changed.
	bool dropped;     // The codec chose to drop the frame (codecCompletionDropped).
	uint16 completion;

	FrameOutcome() : drew(false), dropped(false), completion(0) {}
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
 *    the compositor draws that layer into the destination through the matrix,
 *    the mask and the mode. A matrix that scales is applied by the compositor
 *    with the stepping of the original, any other matrix by mapping the pixels
 *    back.
 * Frames of a temporal codec depend on the ones before: the sequence keeps the
 * state in the codec instance and flush() makes the next frame stand alone.
 */
class DecompressionSequence {
public:
	~DecompressionSequence();

	/** The description the sequence was begun with. */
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

	/** Draw into another place; the codec is asked again what it wants. */
	QuickTime::ComponentResult setDestination(const IcmDestination &destination);

	/** Set the matrix of the sequence (SetDSequenceMatrix). */
	QuickTime::ComponentResult setMatrix(const QuickTime::Matrix &matrix);

	/** Set the mask region; 0 clears it (SetDSequenceMask). */
	QuickTime::ComponentResult setMask(const QuickTime::Region *mask);

	/** Set the matte of the track; 0 clears it (SetDSequenceMatte). */
	QuickTime::ComponentResult setMatte(const Matte *matte);

	/** Set the transfer mode and its opcolor (SetDSequenceTransferMode). */
	QuickTime::ComponentResult setTransferMode(const GraphicsMode &mode);

	/**
	 * Set the accuracy of the decode (SetDSequenceAccuracy): 0 to 1024, 768
	 * being normal.
	 */
	void setAccuracy(uint32 accuracy);

	/**
	 * Decompress a frame (DecompressSequenceFrame).
	 *
	 * @param data     The compressed bytes of the sample.
	 * @param flags    codecFlag... bits.
	 * @return kNoErr, kCodecBadDataErr (the destination keeps the previous
	 *         image), kCodecNothingToBlitErr (the frame changed nothing that is
	 *         visible; callers treat it as success), or another error
	 */
	QuickTime::ComponentResult decompressFrame(const byte *data, uint32 size, uint32 flags, FrameOutcome &outcome);

	/**
	 * Make the next frame stand alone (CDSequenceFlush): after a seek or a
	 * change of rate.
	 */
	QuickTime::ComponentResult flush();

	/**
	 * Whether another description can use this sequence
	 * (CDSequenceEquivalentImageDescription): the same codec, size, depth and
	 * colour table.
	 */
	bool isEquivalent(const QuickTime::SampleDescription &other);

private:
	friend class ImageCodecManager;

	DecompressionSequence(ImageCodecManager &manager, Compositor &compositor, const QuickTime::SampleDescription &description);

	ImageCodecManager &_manager;
	Compositor &_compositor;
	const QuickTime::SampleDescription *_description;
	CodecCandidate _codec;
	QuickTime::ComponentInstance *_instance;
	IcmDestination _destination;
	QuickTime::Matrix _matrix;
	const QuickTime::Region *_mask;
	const Matte *_matte;
	GraphicsMode _mode;
	uint32 _accuracy;
	CodecWants _wants;
	uint32 _sequenceId;
	int32 _frameNumber;
};

/**
 * The image compression manager of the modern engine: the choice of the
 * codec, the sequences that decompress with it, and the decoding of mattes.
 *
 * Choosing the codec is the rule of the original, which is not the legacy
 * negotiation: the candidates are the components {'imdc', format} in registry
 * order that answer GetCodecInfo; the one with the lowest decompressionSpeed
 * wins and, of equal speeds, the first; a candidate whose flags lack the
 * required ones, or that a sequence rejected, is passed over; with the
 * capability kCapUserPreferredCodecs the codecs the user prefers, in their
 * order, beat the fastest. The list is made again when a component of the type
 * is registered or captured (the manager's seed changes).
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

	/**
	 * Choose the codec of a format (ICM_SelectBestCodecComponent).
	 *
	 * @param format         The compressor fourcc of the image description.
	 * @param requiredFlags  Bits that the component flags must all have; 0 for none.
	 * @param candidate      Receives the winner.
	 * @return kNoErr, or kNoCodecErr when nothing qualifies
	 */
	QuickTime::ComponentResult selectCodec(QuickTime::OSType format, uint32 requiredFlags, CodecCandidate &candidate);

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
