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

#include "common/util.h"

#include "graphics/blit.h"

#include "video/quicktime/common/matrix.h"
#include "video/quicktime/common/pixel/converter.h"
#include "video/quicktime/modern/codec_formats.h"
#include "video/quicktime/modern/codec_transcode.h"
#include "video/quicktime/modern/effects.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/icm.h"
#include "video/quicktime/modern/indexed.h"
#include "video/quicktime/modern/matte.h"
#include "video/quicktime/modern/transfer.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The bits that a codec answers when a frame is finished: it is done with the source data and with
// the destination.
const uint16 kCompletionDone = 3;
const uint16 kCompletionDropped = 1 << 6;

// A matrix that scales to nothing leaves nothing to draw (the scale of a rotation is not in the
// diagonal).
bool hasNothingToDraw(const Matrix &matrix) {
	return matrixType(matrix) < kMatrixRotate && (matrix.m[0][0] == 0 || matrix.m[1][1] == 0);
}

uint32 catchUpCondition(uint32 flags) {
	return (flags & kFrameCatchUp) ? (uint32)kConditionCatchUp : 0;
}

// A matrix that scales and moves by positive factors: what a rectangle copy does and a codec that
// scales may be given.
bool isSimpleMatrix(const Matrix &matrix) {
	return matrixType(matrix) < kMatrixRotate && matrix.m[0][0] > 0 && matrix.m[1][1] > 0;
}

// The pairs of pixel formats that the converters handle when a picture is drawn through a mask: an
// indexed picture only to an indexed device, 16 bit ones to the 16 bit and the indexed formats, 24
// bit ones in the order of the memory to everything but the other order of 24 bits, 32 bit ones
// that start with alpha to everything, and the other order of 24 bits to the formats of 16 and 32
// bits and its own. The 32 bit formats that end with alpha or are in another order have none, but
// the one of the display, which 4.1.2 and 5.02 have converters for. None of them draws to a device
// of 1, 2 or 4 bits.
// indexedDepth: the depth of the device when it is indexed, 0 for the others.
bool hasMaskedConverter(Version version, uint32 source, uint32 destination, uint indexedDepth) {
	const bool indexedDestination = indexedDepth != 0;

	if (indexedDepth != 0 && indexedDepth < 8)
		return false;

	switch (source) {
	case kPixel8Indexed:
		return indexedDestination;
	case kPixel16BE555:
	case kPixel16LE555:
	case kPixel16LE565:
		return indexedDestination || destination == kPixel16BE555 || destination == kPixel16LE555 || destination == kPixel16LE565;
	case kPixel24RGB:
		return indexedDestination || destination != kPixel24BGR || version >= kVersion4_12;
	case kPixel32ARGB:
		return true;
	case kPixel32BGRA:
		return version >= kVersion4_12;
	case kPixel24BGR:
		return !indexedDestination && destination != kPixel24RGB;
	default:
		return false;
	}
}

// The codecs that draw a picture at exactly twice its size by themselves (Indeo 4 with a filter of
// its own, the others by repeating the pixels): the converters have nothing to smooth. The other
// ones leave the doubling to the converters of the image compression manager, which make it smooth.
bool scalesDoubleByItself(OSType format, uint16 dataDepth) {
	switch (format) {
	case MKTAG('r', 'p', 'z', 'a'):
	case MKTAG('c', 'v', 'i', 'd'):
	case MKTAG('s', 'm', 'c', ' '):
	case MKTAG('I', 'V', '4', '1'):
		return true;
	case MKTAG('r', 'l', 'e', ' '):
		return dataDepth == 16 || dataDepth == 24 || dataDepth == 32;
	default:
		return false;
	}
}

// A picture that is drawn through a mask, or that the destination cuts (what falls outside is
// masked), is drawn by the converters of the masked kind.
bool drawsThroughMask(const Region *mask, const Common::Rect &surface, const Common::Rect &dispatch) {
	const bool cut = !surface.contains(dispatch);
	const bool masked = mask && !(mask->isRect() && mask->bounds().contains(dispatch));
	return cut || masked;
}

// The masked drawing goes to QuickDraw when there is no converter for the format of the picture:
// the stretch is then the one of CopyBits.
bool stretchedByQuickDraw(Version version, const GraphicsMode &mode, const Matrix &matrix, const Region *mask, uint32 sourceFormat,
		uint32 destinationFormat, uint indexedDepth, const Common::Rect &surface, const Common::Rect &dispatch) {
	if ((mode.mode & ~kModeDitherCopy) != kModeSrcCopy || matrixType(matrix) < kMatrixScale)
		return false;

	return drawsThroughMask(mask, surface, dispatch) && !hasMaskedConverter(version, sourceFormat, destinationFormat, indexedDepth);
}

// The converters that draw a picture of a sequence of high accuracy leave a reduction to CopyBits,
// and the dither for a display of 256 colours or fewer, whose stretch is smoother. The alpha
// modes and the matrices that turn or flip a picture keep the converters.
bool leftToQuickDraw(uint32 accuracy, const GraphicsMode &mode, const Matrix &matrix, const Common::Rect &source, const Common::Rect &destination,
		bool targetIsIndexed, uint targetDepth) {
	if (accuracy <= 0x200 || matrixType(matrix) > kMatrixScaleTranslate || matrix.m[0][0] < 0 || matrix.m[1][1] < 0)
		return false;

	const uint16 number = mode.mode & ~kModeDitherCopy;
	if (number == kModeStraightAlpha || number == kModeStraightAlpha + 1 || number == kModeStraightAlpha + 2 || number == kModeStraightAlphaBlend)
		return false;

	const bool dithers = (mode.mode & ~kModeDitherCopy) == kModeSrcCopy && (mode.mode & kModeDitherCopy) != 0;
	if (dithers && targetIsIndexed && targetDepth <= 8)
		return true;

	return matrixType(matrix) >= kMatrixScale && (destination.width() < source.width() || destination.height() < source.height());
}

// The decoder of 16 bit run length pictures that draws through a mask opens it at the first pixel of
// the first row of the picture with the pixel still hidden when the row starts visible: the pattern
// of that row comes out one pixel to the right, so that its first pixel is left as it was and the
// pixel after its last visible run is drawn, which lands in the next row when the run ends at the
// edge of the destination.
//
// shown: where the picture is drawn, as the mask and the edge of the destination leave it.
// target: where the picture lands. result: shown with the first row moved. wrapped: the column of
// the picture whose pixel is drawn at the start of the next row, -1 for none.
bool shiftFirstRow(const Region &shown, const Common::Rect &surface, const Common::Rect &target, Region &result, int &wrapped) {
	wrapped = -1;
	const int row = target.top;
	if (row < 0 || row >= surface.bottom || !shown.contains(target.left, row))
		return false;

	result = shown;
	Region first(Common::Rect(surface.left, row, surface.right, row + 1));
	result.subtract(first);

	bool previous = false;
	for (int x = target.left; x < target.right + 1 && x <= surface.right; x++) {
		if (previous && x < surface.right)
			result.unionRect(Common::Rect(x, row, x + 1, row + 1));

		if (previous && x == surface.right && x - target.left < target.width() && row + 1 < surface.bottom)
			wrapped = x - target.left;

		previous = x < surface.right && shown.contains(x, row);
	}

	return true;
}

} // End of anonymous namespace

/**
 * Carries the progress of a codec to the observer of the sequence and
 * remembers that the observer asked for the frame to be abandoned.
 */
class DecompressionSequence::Progress : public ProgressSink {
public:
	explicit Progress(FrameObserver *observer) : _observer(observer), _aborted(false) {}

	bool update(uint32 done, uint32 total) override {
		if (_observer && !_observer->frameProgress(done, total))
			_aborted = true;

		return !_aborted;
	}

	bool aborted() const { return _aborted; }

private:
	FrameObserver *_observer;
	bool _aborted;
};

DecompressionSequence::DecompressionSequence(ImageCodecManager &manager, Compositor &compositor, const SampleDescription &description) :
		_manager(manager), _compositor(compositor), _description(&description), _source(&description), _transcoder(nullptr), _explicitCodec(0), _instance(nullptr),
		_mask(nullptr), _matte(nullptr),
		_extraColumns(0), _extraRows(0),
		_accuracy(512), _decodeFormat(0), _bufferFormat(0), _layerFormat(0), _layerColors(0), _path(kPathDirect), _sequenceId(0), _frameNumber(0),
		_pending(kConditionAll | kConditionFirstFrame), _negotiated(false), _hasDecoded(false), _newBuffer(0), _layerValid(false), _lastDirect(false),
		_layer(nullptr), _observer(nullptr), _effect(nullptr) {
	static uint32 sequenceCounter = 0;
	_sequenceId = ++sequenceCounter;
	matrixIdentity(_matrix);
}

DecompressionSequence::~DecompressionSequence() {
	releaseLayer();
	closeCodec();
	endTranscode();
}

void DecompressionSequence::endTranscode() {
	if (_transcoder) {
		_manager.components().call(_transcoder, kImageTranscoderFlush, nullptr);
		_manager.components().close(_transcoder);
		_transcoder = nullptr;
	}
}

void DecompressionSequence::closeCodec() {
	if (_instance) {
		_manager.components().close(_instance);
		_instance = nullptr;
	}

	_codec = CodecCandidate();
}

void DecompressionSequence::releaseLayer() {
	if (_layer) {
		_compositor.releaseLayer(_layer);
		_layer = nullptr;
	}
}

ComponentResult DecompressionSequence::start(const IcmDestination &destination, const SequenceSetup &setup, ComponentID explicitCodec) {
	if (!destination.surface)
		return kParamErr;

	if (_description->kind != kMediaVideo || _description->video.width == 0 || _description->video.height == 0)
		return kBadImageDescription;

	_destination = destination;
	_sourceRect = Common::Rect();
	_explicitCodec = explicitCodec;
	_matrix = setup.matrix;
	_mask = setup.mask;
	_matte = setup.matte;
	_mode = setup.mode;

	const byte *data = setup.data;
	uint32 size = setup.dataSize;
	ComponentResult built = findCandidates();
	if (built != kNoErr) {
		// the frames of a format that no codec decodes may be made into those of one that does, which
		// the codec is asked about without the first frame
		built = transcodeDescription(built);
		data = nullptr;
		size = 0;
	}

	if (built != kNoErr)
		return built;

	const ComponentResult result = negotiate(_pending, 0, data, size);

	// The first frame asks the codec again, with the frame in hand
	if (result == kNoErr)
		_negotiated = false;

	return result;
}

// The codecs that may decode the description: the one that the caller names, or else the ones of its
// format
ComponentResult DecompressionSequence::findCandidates() {
	_candidates.clear();
	if (_explicitCodec) {
		// the caller names the codec: it is the only candidate, whatever its speed and flags
		ComponentDescription named;
		ComponentInfo info;
		if (!_manager.components().describe(_explicitCodec, named, info) || named.type != kImageCodecComponentType)
			return kNoCodecErr;

		if (named.subType != _description->format)
			return kNoCodecErr;

		CodecCandidate candidate;
		ComponentInstance *probe = _manager.components().open(_explicitCodec);
		if (!probe)
			return kCantOpenHandler;

		const ComponentResult answer = _manager.components().call(probe, kImageCodecGetCodecInfo, &candidate.info);
		_manager.components().close(probe);
		if (answer != kNoErr)
			return answer;

		candidate.component = _explicitCodec;
		candidate.componentFlags = named.flags;
		candidate.score = candidate.info.decompressionSpeed;
		_candidates.push_back(candidate);
		return kNoErr;
	}

	return _manager.buildCandidates(_description->format, _candidates);
}

// No codec decodes the format of the description: a transcoder that makes a format that one decodes
// gives the description that the sequence goes on with. The answer is that of the search for the codec
// when there is no transcoder.
ComponentResult DecompressionSequence::transcodeDescription(ComponentResult missing) {
	ComponentInstance *transcoder = nullptr;
	SampleDescription expanded;
	const ComponentResult result = _manager.beginTranscode(*_source, 0, transcoder, expanded, nullptr, 0);
	if (result != kNoErr)
		return result == kCantFindHandler ? missing : result;

	_expanded = expanded;
	_description = &_expanded;
	_transcoder = transcoder;
	const ComponentResult found = findCandidates();
	if (found != kNoErr) {
		endTranscode();
		_description = _source;
	}

	return found;
}

ComponentResult DecompressionSequence::openCandidate(const CodecCandidate &candidate) {
	ComponentInstance *instance = nullptr;
	const ComponentResult result = _manager.components().openComponent(candidate.component, instance);
	if (result != kNoErr || !instance)
		return result != kNoErr ? result : (ComponentResult)kCantOpenHandler;

	_instance = instance;
	_codec = candidate;
	return kNoErr;
}

OSType DecompressionSequence::destinationTag() const {
	return pixelFormatTagOf(_destination.surface->format, _destination.depth);
}

Common::Rect DecompressionSequence::imageRect() const {
	return Common::Rect(_description->video.width, _description->video.height);
}

Common::Rect DecompressionSequence::wantedRect() const {
	const Common::Rect whole = imageRect();
	if (_sourceRect.isEmpty())
		return whole;

	Common::Rect wanted = _sourceRect;
	wanted.clip(whole);
	return wanted;
}

Common::Rect DecompressionSequence::dispatchRect() const {
	return landingRect(wantedRect());
}

// The part of the picture that is drawn: the wanted part of the image, with the room that the codec decoded into
// when the picture is asked for whole
Common::Rect DecompressionSequence::pictureRect() const {
	Common::Rect rect = wantedRect();
	if (_sourceRect.isEmpty()) {
		rect.right += MIN(_extraColumns, _wants.extendWidth);
		rect.bottom += MIN(_extraRows, _wants.extendHeight);
	}

	return rect;
}

// Where a part of the image lands, in the coordinates of the destination surface
Common::Rect DecompressionSequence::landingRect(const Common::Rect &wanted) const {
	Common::Rect rect = wanted;
	transformRect(_matrix, rect);
	rect.translate(-_destination.rect.left, -_destination.rect.top);
	return rect;
}

void DecompressionSequence::setPictureExtension(uint16 columns, uint16 rows) {
	_extraColumns = columns;
	_extraRows = rows;
}

void DecompressionSequence::codecExtension(uint16 &columns, uint16 &rows) const {
	columns = _wants.extendWidth;
	rows = _wants.extendHeight;
}

// The mask that a codec is given: the mask of the sequence, cut to the part of the picture that the destination holds when the picture lands
// partly outside it
const Region *DecompressionSequence::codecMask() const {
	if (!_destination.surface)
		return _mask;

	const Common::Rect target = dispatchRect();
	Common::Rect visible = target;
	visible.clip(Common::Rect(_destination.surface->w, _destination.surface->h));
	if (visible == target)
		return _mask;

	visible.translate(_destination.rect.left, _destination.rect.top);
	_cutMask.setRect(visible);
	if (_mask)
		_cutMask.intersectWith(*_mask);

	return &_cutMask;
}

void DecompressionSequence::fillFrame(IcmFrame &frame, uint32 conditions) const {
	frame.description = _description;
	frame.sequenceId = _sequenceId;
	frame.frameNumber = _frameNumber;
	frame.conditions = conditions;
	frame.accuracy = _accuracy;
	frame.sourceRect = wantedRect();
	frame.destinationRect = dispatchRect();
	frame.destinationOrigin = Common::Point(frame.destinationRect.left, frame.destinationRect.top);
	frame.matrix = _matrix;
	frame.mode = _mode;
	frame.mask = codecMask();
	frame.destinationFormat = (PixelFormatTag)destinationTag();
	frame.displayFormat = (PixelFormatTag)destinationTag();
	frame.palette = _destination.palette;
	frame.paletteSize = _destination.paletteSize;
	frame.offscreen = _destination.offscreen;
	frame.effect = _effect;
}

ComponentResult DecompressionSequence::negotiate(uint32 conditions, uint32 callerFlags, const byte *data, uint32 size) {
	ComponentResult last = kNoCodecErr;
	Common::Array<ComponentID> noPreference;

	for (;;) {
		uint winner = 0;
		if (_manager.selectFromList(_candidates, 0, 0, _preferred.empty() ? noPreference : _preferred, winner) != kNoErr)
			return last;

		CodecCandidate &candidate = _candidates[winner];
		if (!_instance || _codec.component != candidate.component) {
			closeCodec();
			const ComponentResult opened = openCandidate(candidate);
			if (opened != kNoErr) {
				last = opened;
				candidate.rejected = true;
				if (_explicitCodec)
					return opened;

				continue;
			}
		}

		last = negotiateWith(candidate, conditions, callerFlags, data, size);
		if (last == kNoErr)
			return kNoErr;

		// the only candidate has nothing to give way to; the others are passed over until the list
		// is made again
		if (_candidates.size() == 1)
			return last;

		candidate.rejected = true;
		closeCodec();
	}
}

ComponentResult DecompressionSequence::negotiateWith(CodecCandidate &candidate, uint32 conditions, uint32 callerFlags, const byte *data, uint32 size) {
	// The codec is asked about the whole picture, before its last band
	IcmFrame frame;
	fillFrame(frame, (conditions & ~(uint32)kConditionLastBand) | kConditionFirstBand);
	frame.callerFlags = callerFlags;
	frame.data = data;
	frame.size = size;
	frame.startLine = 0;
	frame.stopLine = _description->video.height;

	CodecWants wants;
	ImageCodecPreDecompressParams params;
	params.frame = &frame;
	params.wants = &wants;
	const ComponentResult result = _manager.components().call(_instance, kImageCodecPreDecompress, &params);
	if (result != kNoErr)
		return result;

	_wants = wants;
	collectFormats(_wants, _formats);
	sortFormatsBySpeed(_formats, _manager.version());
	// the picture of the codec is in the first format of its list that the ICM can convert; a
	// format of indexes is the one of the destination itself, so a codec that offers full colour as
	// well is decoded to that
	_bufferFormat = 0;
	for (uint pass = 0; pass < 2 && !_bufferFormat; pass++) {
		for (uint i = 0; i < _formats.size() && !_bufferFormat; i++) {
			Graphics::PixelFormat format;
			if (!pixelFormatConvertible(_formats[i], _manager.version()))
				continue;

			// 3.0: a codec that draws at the size of the target, to an indexed display, draws in the colours of the display
			const bool indexedBuffer = _manager.version() < kVersion4_12 && buffersAtTarget() && _formats[i] == kPixel8Indexed &&
				_destination.surface->format.bytesPerPixel == 1;
			if (pass == 1 || indexedBuffer || (pixelFormatOfTag((PixelFormatTag)_formats[i], format) && format.bytesPerPixel > 1))
				_bufferFormat = _formats[i];
		}
	}

	if (!decide())
		return kMemFullErr;

	_negotiated = true;
	return kNoErr;
}

bool DecompressionSequence::goesDirect(uint32 frameFlags, int &matched) const {
	const CodecWants &wants = _wants;
	matched = findFormat(_formats, destinationTag());

	if (matched < 0)
		return false;

	// the frame must be drawn as it is decoded
	if (frameFlags & (kFrameNoScreenUpdate | kFrameUseImageBuffer | kFrameOnlyScreenUpdate))
		return false;

	if (wants.flags & kIcmRequiresOffscreen)
		return false;

	// no room for the codec to write blocks beyond the image
	if (wants.extendWidth || wants.extendHeight)
		return false;

	if (wants.flags & kIcmWantsSpecialScaling)
		return false;

	const Common::Rect wanted = wantedRect();
	const Common::Rect target = dispatchRect();
	const bool simple = isSimpleMatrix(_matrix);
	if (!simple) {
		if (!(wants.flags & kIcmCanTransform))
			return false;
	} else if (target.width() != wanted.width() || target.height() != wanted.height()) {
		if (!(wants.flags & kIcmCanScale))
			return false;
	}

	// the codec writes straight into the surface: the image must land inside it, whole, unless
	// the codec leaves out what the surface cuts
	// a codec that draws where the picture lands clips the shapes to the part that is inside when it takes a mask that is a rectangle
	const Common::Rect surfaceRect(_destination.surface->w, _destination.surface->h);
	if (!surfaceRect.contains(target)) {
		const bool leavesOut = (wants.flags & kIcmCanClipRectangular) && surfaceRect.intersects(target);
		const bool clipsShapes = buffersAtTarget() && !_mask && (wants.flags & (kIcmCanMask | kIcmCanClipRectangular));
		if (!leavesOut && !clipsShapes)
			return false;
	}

	if (wanted != imageRect() && !(wants.flags & kIcmCanSrcExtract))
		return false;

	if (_matte && !(wants.flags & kIcmCanMatte))
		return false;

	if (!_mode.isCopy() && !(wants.flags & kIcmCanTransferMode))
		return false;

	// A mask is drawn through a buffer where the codec draws the picture at its size, white at the start, even when the codec clips to a rectangle
	if (_mask && buffersAtTarget())
		return false;

	// A turned or skewed picture is shown through the outline of its corners, which is a mask too: a buffer does that, and from 4.1.2 on a
	// codec that took the mask when it was asked what it wants is trusted with it
	if (turnsPicture() && (_manager.version() < kVersion4_12 || !(wants.flags & kIcmCanMask)))
		return false;

	if (_mask && !(wants.flags & kIcmCanMask) && !((wants.flags & kIcmCanClipRectangular) && _mask->isRect()))
		return false;

	// an indexed destination has its own colour table: data that holds indexes must be written in
	// terms of it
	if (_destination.surface->format.bytesPerPixel == 1 && descriptionDataDepth(_description->video.depth) <= 8 && !(wants.flags & kIcmCanRemapColor)) {
		DescriptionPalette palette;
		if (!descriptionPalette(*_description, palette) || palette.colors != _destination.paletteSize || !_destination.palette ||
				memcmp(palette.rgb, _destination.palette, palette.colors * 3) != 0)
			return false;
	}

	return true;
}

bool DecompressionSequence::decide() {
	int matched = -1;
	if (goesDirect(0, matched)) {
		_path = kPathDirect;
		_decodeFormat = _formats[matched];
		return true;
	}

	// the codec decodes into a picture of its own: the first format of its list that the ICM can
	// convert
	_path = kPathIntermediate;
	_decodeFormat = _bufferFormat;
	return _bufferFormat != 0;
}

// The format that the converters see the picture in: the codecs that write colours of 8 to 24 bits
// as words of the display give them to the converters as 32 bit pixels of the display
uint32 DecompressionSequence::formatOfPicture() const {
	switch (_description->format) {
	case MKTAG('r', 'l', 'e', ' '):
	case MKTAG('c', 'v', 'i', 'd'):
	case MKTAG('r', 'p', 'z', 'a'):
	case MKTAG('s', 'm', 'c', ' '):
		return _destination.surface->format.bytesPerPixel == 4 ? (uint32)kPixel32BGRA : _bufferFormat;
	default:
		return _bufferFormat;
	}
}

ComponentResult DecompressionSequence::ensureLayer() {
	Graphics::PixelFormat format;
	if (!pixelFormatOfTag((PixelFormatTag)_bufferFormat, format))
		return kMemFullErr;

	Common::Rect bounds(_description->video.width + _wants.extendWidth, _description->video.height + _wants.extendHeight);
	if (buffersAtTarget()) {
		const Common::Rect target = dispatchRect();
		if (target.isValidRect() && !target.isEmpty())
			bounds = Common::Rect(target.width(), target.height());

		// A picture that is only scaled and moved has a buffer of the size that the scale gives it; the blit stretches it to where it lands
		const Common::Rect wanted = wantedRect();
		if (isSimpleMatrix(_matrix) && !_matte && !wanted.isEmpty()) {
			const int width = (int)(((int64)_matrix.m[0][0] * (wanted.width() + _wants.extendWidth) + 0x8000) >> 16);
			const int height = (int)(((int64)_matrix.m[1][1] * (wanted.height() + _wants.extendHeight) + 0x8000) >> 16);
			if (width > 0 && height > 0)
				bounds = Common::Rect(width, height);
		}
	}

	if (_layer && _layer->bounds() == bounds && _layer->surface().format == format && _layerFormat == _bufferFormat)
		return kNoErr;

	releaseLayer();
	_layer = _compositor.newLayer(bounds, format);
	if (!_layer || _layer->surface().w != bounds.width() || _layer->surface().h != bounds.height()) {
		releaseLayer();
		return kMemFullErr;
	}

	_layerFormat = _bufferFormat;
	_layerValid = false;

	// the data of an indexed picture means what the colour table of the description says
	_layerColors = 0;
	DescriptionPalette palette;
	if (format.bytesPerPixel == 1 && (isEffect() || buffersAtTarget()) && _destination.palette && _destination.paletteSize) {
		// the picture of an effect is made in the colours of the display
		_layer->setPalette(_destination.palette, _destination.paletteSize, 0);
		_layerColors = _destination.paletteSize;
	} else if (format.bytesPerPixel == 1 && layerPalette(*_description, _bufferFormat, palette)) {
		_layer->setPalette(palette.rgb, palette.colors, _description->video.colorTable.seed);
		_layerColors = palette.colors;
	}

	return kNoErr;
}

ComponentResult DecompressionSequence::setDestination(const IcmDestination &destination) {
	if (!destination.surface)
		return kParamErr;

	uint32 changed = kConditionNewDestination;
	if (!_destination.surface || destination.surface->format != _destination.surface->format || destination.depth != _destination.depth)
		changed |= kConditionNewDepth;

	if (destination.palette != _destination.palette || destination.paletteSize != _destination.paletteSize)
		changed |= kConditionNewClut;

	_destination = destination;
	invalidate(changed);
	return kNoErr;
}

ComponentResult DecompressionSequence::setMatrix(const Matrix &matrix) {
	if (matrixEqual(matrix, _matrix))
		return kNoErr;

	_matrix = matrix;
	invalidate(kConditionNewTransform);
	return kNoErr;
}

ComponentResult DecompressionSequence::setMask(const Region *mask) {
	_mask = mask;
	invalidate(kConditionNewMask);
	return kNoErr;
}

ComponentResult DecompressionSequence::setMatte(const Matte *matte) {
	_matte = matte;
	invalidate(kConditionNewMatte);
	return kNoErr;
}

ComponentResult DecompressionSequence::hitTestData(int x, int y, uint32 hitFlags, bool &hit) {
	hit = false;
	if (!_instance)
		return kBadComponentInstance;

	ImageCodecHitTestParams params;
	params.x = x;
	params.y = y;
	params.flags = hitFlags;
	const ComponentResult result = _manager.components().call(_instance, kImageCodecHitTestDataWithFlags, &params);
	hit = params.hit;
	return result;
}

ComponentResult DecompressionSequence::setTransferMode(const GraphicsMode &mode) {
	_mode = mode;
	invalidate(kConditionNewTransferMode);
	return kNoErr;
}

ComponentResult DecompressionSequence::setSourceRect(const Common::Rect &rect) {
	_sourceRect = rect;
	invalidate(kConditionNewSourceRect);
	return kNoErr;
}

void DecompressionSequence::setAccuracy(uint32 accuracy) {
	if (accuracy == _accuracy)
		return;

	_accuracy = accuracy;
	invalidate(kConditionNewAccuracy);
}

void DecompressionSequence::setPreferredCodecs(const Common::Array<ComponentID> &codecs) {
	_preferred = codecs;
	invalidate(0);
}

void DecompressionSequence::invalidate(uint32 conditions) {
	_pending |= conditions;
	_negotiated = false;
}

ComponentResult DecompressionSequence::callCodec(const IcmFrame &frame, uint16 &completion) {
	ImageCodecBandParams params;
	params.frame = &frame;
	const ComponentResult result = _manager.components().call(_instance, kImageCodecBandDecompress, &params);
	completion = params.completion;
	return result;
}

ComponentResult DecompressionSequence::decodeDirect(const byte *data, uint32 size, uint32 flags, Progress &progress, FrameOutcome &outcome) {
	const Common::Rect target = dispatchRect();
	const Common::Rect surfaceRect(_destination.surface->w, _destination.surface->h);

	// A codec that draws where the picture lands is given the whole surface when the picture lands partly outside it, and draws from the
	// place that it has there
	const bool cut = buffersAtTarget() && !surfaceRect.contains(target);
	Common::Rect visible = target;
	visible.clip(surfaceRect);
	if (!buffersAtTarget() && _mask && _mask->isRect() && (_wants.flags & kIcmCanClipRectangular)) {
		Common::Rect shown = _mask->bounds();
		shown.translate(-_destination.rect.left, -_destination.rect.top);
		visible.clip(shown);
	}

	if (visible.isEmpty())
		return kNoErr;

	Graphics::Surface view = _destination.surface->getSubArea(cut ? surfaceRect : visible);

	IcmFrame frame;
	fillFrame(frame, _pending | kConditionFirstBand | kConditionLastBand | (_hasDecoded ? 0 : (uint32)kConditionFirstFrame) | catchUpCondition(flags));
	if (!buffersAtTarget() && visible != target)
		frame.visibleRect = visible;

	frame.data = data;
	frame.size = size;
	frame.callerFlags = flags;
	frame.destination = &view;
	if (cut)
		frame.destinationOrigin = Common::Point(0, 0);

	// The codec clips to the box of what is shown: the corners of a turned picture, as far as the destination holds them
	Region shown;
	if (turnsPicture()) {
		outlineRegion(_matrix, wantedRect(), shown);
		if (frame.mask)
			shown.intersectWith(*frame.mask);

		shown.setRect(shown.bounds());
		frame.mask = &shown;
	}

	frame.progress = &progress;

	// the band starts at a multiple of the smallest band, and the codec may write blocks beyond the
	// image
	const int32 minimum = MAX<int32>(_wants.bandMin, 1);
	frame.startLine = frame.sourceRect.top - frame.sourceRect.top % minimum;
	frame.stopLine = frame.sourceRect.bottom + _wants.extendHeight;

	uint16 completion = 0;
	const ComponentResult result = callCodec(frame, completion);
	outcome.completion = completion;
	outcome.dropped = (completion & kCompletionDropped) != 0;
	if (result == kNoErr && !outcome.dropped) {
		outcome.drew = true;
		outcome.changed = visible;
	}

	return result;
}

ComponentResult DecompressionSequence::decodeIntermediate(const byte *data, uint32 size, uint32 flags, Progress &progress, FrameOutcome &outcome) {
	ComponentResult result = ensureLayer();
	if (result != kNoErr)
		return result;

	outcome.usedImageBuffer = true;
	if (buffersAtTarget()) {
		// The buffer of the picture that a codec draws where it lands is cleared to white when it is the buffer of the sequence, to nothing
		// when it is made for the draw, and holds the pixels of the destination where it asks for them, which are the pixels that are shown
		Graphics::Surface &image = *_layer->surface().surfacePtr();
		uint32 clear = 0;
		if (flags & kFrameUseImageBuffer) {
			clear = image.format.ARGBToColor(255, 255, 255, 255);
			if (image.format.bytesPerPixel == 1 && _layerColors) {
				IndexedDevice device(_manager.version());
				device.setPalette(8, _layer->palette(), _layerColors);
				clear = device.nearest(255, 255, 255);
			}
		}

		image.fillRect(Common::Rect(image.w, image.h), clear);
	}

	// The run length codec of 32 bit data asks for no format list when the destination has 16 bits or fewer, and the buffer that the ICM
	// makes then, of a numbered pixel format, is erased to white when it is made. The codec leaves the pixels that its data skips as they are:
	// the part of the picture that the matte of a turned picture reaches without the data writing it is white
	Graphics::Surface kept;
	const bool keepsSkipped = !buffersAtTarget() && _destination.surface->format.bytesPerPixel <= 2 && _matte && !_matte->shortRows &&
		_description->format == MKTAG('r', 'l', 'e', ' ') && descriptionDataDepth(_description->video.depth) == 32;
	if (keepsSkipped) {
		Graphics::Surface &image = *_layer->surface().surfacePtr();

		if (!_layerValid) {
			uint32 white = image.format.ARGBToColor(0, 255, 255, 255);
			if (image.format.bytesPerPixel == 1 && _layerColors) {
				IndexedDevice device(_manager.version());
				device.setPalette(8, _layer->palette(), _layerColors);
				white = device.nearest(255, 255, 255);
			}

			image.fillRect(Common::Rect(image.w, image.h), white);
		}

		kept.copyFrom(image);
	}

	// A picture that a codec draws where it lands, into the buffer of the sequence for later, does not read the destination
	// A codec that does the transfer mode itself blends into the picture that is under it, so that picture is read into the buffer first
	if (((_wants.flags & kIcmWantsDestinationPixels) && !(buffersAtTarget() && (flags & kFrameUseImageBuffer))) || appliesModeItself())
		copyDestinationToLayer();

	IcmFrame frame;
	fillFrame(frame, _pending | _newBuffer | kConditionFirstBand | kConditionLastBand | (_hasDecoded ? 0 : (uint32)kConditionFirstFrame) |
		catchUpCondition(flags));
	frame.data = data;
	frame.size = size;
	frame.callerFlags = flags;

	// The buffer lies inside the picture whole: the part that is shown is cut when the buffer is drawn
	frame.mask = _mask;

	// A picture that is scaled and moved lands at the corner of its buffer: the codec is given the scale only
	if (buffersAtTarget() && isSimpleMatrix(_matrix)) {
		frame.matrix.m[2][0] = 0;
		frame.matrix.m[2][1] = 0;
	}

	frame.destination = _layer->surface().surfacePtr();
	frame.destinationFormat = (PixelFormatTag)_bufferFormat;
	frame.destinationRect = Common::Rect(_layer->surface().w, _layer->surface().h);
	frame.destinationOrigin = Common::Point(0, 0);

	// The codec of the original writes where the picture lands, and what it patterns by the address of the pixel goes by the column there
	if (!buffersAtTarget() && matrixType(_matrix) <= kMatrixTranslate)
		frame.destinationColumn = dispatchRect().left;

	// A codec that handles the matrix draws the picture where it lands, in a buffer of that size; the mask is for the blit that follows
	if (!buffersAtTarget())
		frame.toImageBuffer = true;

	frame.palette = _layerColors ? _layer->palette() : nullptr;
	frame.paletteSize = _layerColors;
	frame.progress = &progress;

	const int32 minimum = MAX<int32>(_wants.bandMin, 1);
	frame.startLine = frame.sourceRect.top - frame.sourceRect.top % minimum;
	frame.stopLine = frame.sourceRect.bottom + _wants.extendHeight;

	uint16 completion = 0;
	result = callCodec(frame, completion);
	outcome.completion = completion;
	outcome.dropped = (completion & kCompletionDropped) != 0;
	if (result != kNoErr || outcome.dropped) {
		kept.free();
		return result;
	}

	if (keepsSkipped) {
		Graphics::Surface &image = *_layer->surface().surfacePtr();
		const int bytes = image.format.bytesPerPixel;

		for (int y = 0; y < image.h && y < kept.h; y++) {
			for (int x = 0; x < image.w && x < kept.w; x++) {
				if (!_matte->isEmpty() && x >= _matte->bounds.left && x < _matte->bounds.right && y >= _matte->bounds.top && y < _matte->bounds.bottom &&
					_matte->alpha[(uint)((y - _matte->bounds.top) * _matte->bounds.width() + (x - _matte->bounds.left))] == 0)
					memcpy(image.getBasePtr(x, y), kept.getBasePtr(x, y), bytes);
			}
		}

		kept.free();
	}

	_layerValid = true;
	if (flags & kFrameNoScreenUpdate)
		return kNoErr;

	return drawLayer(outcome);
}

// A codec that works on the pixels of the destination gets them as the start of its picture
void DecompressionSequence::copyDestinationToLayer() {
	Graphics::Surface &image = *_layer->surface().surfacePtr();
	const Graphics::Surface &destination = *_destination.surface;

	// What is read is the place of the picture, as high as the buffer is: the rows are counted from the scale of the picture
	Common::Rect target = dispatchRect();
	if (buffersAtTarget() && image.h < target.height())
		target.bottom = target.top + image.h;

	Common::Rect visible = target;
	visible.clip(Common::Rect(destination.w, destination.h));
	if (visible.isEmpty())
		return;

	// The buffer of a picture that is scaled has the size that the scale gives, not the one of the place where it lands: what the place
	// holds is stretched to it, the part that the destination has to the same part of the buffer
	if (target.width() != image.w || target.height() != image.h) {
		if (!buffersAtTarget())
			return;

		if (destination.format.bytesPerPixel == 1 && !_destination.palette)
			return;

		// The ratio of the stretch is the one of the whole place; what lies outside the destination is not read, and the pixels of the buffer
		// that it would have made are not written
		Graphics::Surface padded;
		padded.create(target.width(), target.height(), destination.format);
		memset(padded.getPixels(), 0, (size_t)padded.pitch * padded.h);
		const int bytes = destination.format.bytesPerPixel;
		for (int y = visible.top; y < visible.bottom; y++) {
			memcpy(padded.getBasePtr(visible.left - target.left, y - target.top), destination.getBasePtr(visible.left, y), (size_t)visible.width() * bytes);
		}

		Common::Rect inside(visible.left - target.left, visible.top - target.top, visible.right - target.left, visible.bottom - target.top);
		int firstColumn = 0, endColumn = image.w, firstRow = 0, endRow = image.h;
		while (firstColumn < endColumn && (int)(((int64)(2 * firstColumn + 1) * padded.w) / (2 * image.w)) < inside.left)
			firstColumn++;

		while (endColumn > firstColumn && (int)(((int64)(2 * (endColumn - 1) + 1) * padded.w) / (2 * image.w)) >= inside.right)
			endColumn--;

		while (firstRow < endRow && (int)(((int64)(2 * firstRow + 1) * padded.h) / (2 * image.h)) < inside.top)
			firstRow++;

		while (endRow > firstRow && (int)(((int64)(2 * (endRow - 1) + 1) * padded.h) / (2 * image.h)) >= inside.bottom)
			endRow--;

		Region written(Common::Rect(firstColumn, firstRow, endColumn, endRow));
		Matrix matrix;
		matrixFromRects(matrix, Common::Rect(padded.w, padded.h), Common::Rect(image.w, image.h));
		TransferOptions options;
		options.mode.mode = kModeDitherCopy;
		options.path = kPathCopyBits;
		options.averagesIndexed = true;
		options.clip = &written;
		const TransferSource source = bytes == 1 ?
			TransferSource(padded, _destination.depth ? _destination.depth : 8, _destination.palette, _destination.paletteSize) :
			TransferSource(padded);
		transferWarp(source, Common::Rect(padded.w, padded.h), matrix, TransferTarget(image), options, _manager.version());
		padded.free();
		return;
	}

	if (image.format == destination.format) {
		image.copyRectToSurface(destination, visible.left - target.left, visible.top - target.top, visible);
		return;
	}

	// The colours of the entries of the table of an indexed destination go to a layer of direct colour, dithered as a copy does it
	if (destination.format.bytesPerPixel == 1 && image.format.bytesPerPixel > 1) {
		if (!_destination.palette)
			return;

		TransferOptions options;
		options.mode.mode = kModeDitherCopy;
		options.diffuse = true;
		Common::Rect landing = visible;
		landing.translate(-target.left, -target.top);
		transferRect(TransferSource(destination, _destination.depth ? _destination.depth : 8, _destination.palette, _destination.paletteSize), visible,
			TransferTarget(image), landing, options, _manager.version());
		return;
	}

	// A layer in another format of direct colour gets the pixels converted
	if (image.format.bytesPerPixel == 1 || destination.format.bytesPerPixel == 1)
		return;

	byte *to = static_cast<byte *>(image.getBasePtr(visible.left - target.left, visible.top - target.top));
	const byte *from = static_cast<const byte *>(destination.getBasePtr(visible.left, visible.top));

	// The pixels that no fast conversion of the library knows are looked up by their channels
	if (visible.width() * visible.height() >= 256 && !Graphics::getFastBlitFunc(image.format, destination.format) &&
		convertDirectPixels(to, image.pitch, image.format, from, destination.pitch, destination.format, visible.width(), visible.height()))
		return;

	Graphics::crossBlit(to, from, image.pitch, destination.pitch, visible.width(), visible.height(), image.format, destination.format);
}

ComponentResult DecompressionSequence::drawLayer(FrameOutcome &outcome) {
	if (!_layer || !_layerValid)
		return kCodecNothingToBlitErr;

	Graphics::Surface &image = *_layer->surface().surfacePtr();

	TransferSource source(image);
	byte remapped[256 * 3];
	if (image.format.bytesPerPixel == 1) {
		const byte *colors = _layer->palette();

		// 3.0: the 8 bit run length and Apple Graphics codecs draw into a picture of 8 bits that has
		// the colour table of the description, for a display of 1, 2 or 4 bits. The codec gives every
		// entry of its table the entry that the inverse table of that table finds for it, so the
		// entries that the inverse table leaves out are drawn with the colour of a neighbour
		const OSType format = _description->format;
		const bool rle8 = format == MKTAG('r', 'l', 'e', ' ') && descriptionDataDepth(_description->video.depth) == 8;
		const bool codecOfTable = format == MKTAG('s', 'm', 'c', ' ') || rle8;
		const bool tableByInverse = _manager.version() < kVersion4_12 && _destination.surface->format.bytesPerPixel == 1 &&
			_destination.depth != 0 && _destination.depth < 8 && _layerColors && codecOfTable;
		if (tableByInverse) {
			IndexedDevice device(_manager.version());
			device.setPalette(8, colors, _layerColors);

			for (uint i = 0; i < _layerColors && i < 256; i++) {
				const byte *rgb = colors + i * 3;
				const byte entry = device.isGray() ? device.quantizeEntry(rgb[0], rgb[1], rgb[2]) : device.entryOf(rgb[0], rgb[1], rgb[2]);
				memcpy(remapped + i * 3, colors + entry * 3, 3);
			}

			colors = remapped;
		}

		const uint sourceDepth = isEffect() || buffersAtTarget() ? 8 : MAX<uint>(descriptionDataDepth(_description->video.depth), 1);
		source = TransferSource(image, sourceDepth, colors, _layerColors);
	}

	TransferTarget target(*_destination.surface);
	if (_destination.surface->format.bytesPerPixel == 1)
		target = TransferTarget(*_destination.surface, _destination.depth ? _destination.depth : 8, _destination.palette, _destination.paletteSize);

	// the mask is given in the coordinates of the port, the kernels want the ones of the surface
	Region clip;
	TransferOptions options;
	options.mode = _mode;
	options.matte = _matte;
	options.raster = _matte != nullptr;

	// The mask of what the data writes makes the converter of a mask draw the picture of a device of 256 colours
	options.maskedDither = _matte && !_matte->shortRows && !_matte->isEmpty() && target.isIndexed();

	// What the effect has blended is copied as it is
	if (appliesModeItself())
		options.mode.mode = kModeDitherCopy;

	options.plain32Target = _destination.plain32 && formatOfPicture() == kPixel32ARGB;

	// Sorenson Video 3 keeps its picture in a buffer of its own, which the original draws without
	// the dither flag
	if (_description->format == MKTAG('S', 'V', 'Q', '3'))
		options.mode.mode &= ~kModeDitherCopy;

	if (_mask) {
		clip = *_mask;
		clip.offset(-_destination.rect.left, -_destination.rect.top);
		options.clip = &clip;
	}

	// A codec that draws a turned picture itself fills the box of its corners: only what is inside the corners is shown
	Region outline;
	if (turnsPicture()) {
		outlineRegion(_matrix, wantedRect(), outline);
		outline.offset(-_destination.rect.left, -_destination.rect.top);
		if (options.clip)
			outline.intersectWith(*options.clip);

		clip = outline;
		options.clip = &clip;
	}

	const bool atTarget = buffersAtTarget();
	const Common::Rect wanted = atTarget ? Common::Rect(image.w, image.h) : pictureRect();
	Common::Rect landed = atTarget ? dispatchRect() : landingRect(wanted);

	// A picture that is only scaled and moved lands from the row that its top rounds to, as high as the scale makes it: the bottom is the
	// rounded sum of that row and the scaled height, not the rounded bottom of the picture, and it is not below the place of the picture
	const Common::Rect scaledPart = wantedRect();
	if (atTarget && isSimpleMatrix(_matrix) && !_matte && !scaledPart.isEmpty() && _matrix.m[1][1] != 0) {
		const Fixed scale = _matrix.m[1][1] < 0 ? (Fixed)(0u - (uint32)_matrix.m[1][1]) : _matrix.m[1][1];
		const Fixed height = fixMul((Fixed)((uint32)(scaledPart.height() + _wants.extendHeight) << 16), scale);
		landed.bottom = MIN<int16>(landed.bottom, fixRound((Fixed)(((uint32)landed.top << 16) + (uint32)height)));
	}

	// The exact doubling, as the rectangles tell it, is smoothed by the converters unless the codec
	// makes it itself
	const Common::Rect &landing = landed;
	options.smoothDouble = !(landing.width() == 2 * wanted.width() && landing.height() == 2 * wanted.height() &&
		scalesDoubleByItself(_description->format, descriptionDataDepth(_description->video.depth)));

	// A scale that lands whole in the destination goes through the warp with the matrix as it is,
	// where a matrix made again from the two rectangles is a step off at some sizes; a picture that
	// the destination cuts is drawn through the rectangles
	const Common::Rect surface(_destination.surface->w, _destination.surface->h);

	// The matte of a track is dithered where the clip lets the picture through and the picture is
	// copied through the bits of it
	Region shown;
	if (_matte && _matte->shortRows && matrixType(_matrix) < kMatrixRotate) {
		const int minimum = MAX<int32>(_wants.bandMin, 1);
		const uint bits = target.isIndexed() ? target.depth : _destination.surface->format.bytesPerPixel * 8;
		if (MatteMask::ofSequence(*_matte, wanted, landed, wanted.top - wanted.top % minimum, options.clip, surface, MatteMask::pixelShift(bits),
				_manager.version(), shown)) {
			options.matte = nullptr;
			options.clip = &shown;
			options.mode = GraphicsMode();
		}
	} else if (_matte && _matte->shortRows) {
		// The first release cannot draw a turned or skewed picture through a matte and draws
		// nothing; the later ones stretch the bits of the matte over the area that the picture
		// covers
		const int minimum = MAX<int32>(_wants.bandMin, 1);
		const uint bits = target.isIndexed() ? target.depth : _destination.surface->format.bytesPerPixel * 8;
		if (MatteMask::ofSequence(*_matte, wanted, landed, wanted.top - wanted.top % minimum, options.clip, surface, MatteMask::pixelShift(bits),
				_manager.version(), shown)) {
			options.matte = nullptr;
			options.clip = &shown;
			options.mode = GraphicsMode();
			MatteMask::paintBlack(target, shown);
		}
	}

	// the window of the original has its 24 bit pixels in the order of a Windows bitmap
	const uint32 destinationFormat = _destination.surface->format.bytesPerPixel == 3 ? (uint32)kPixel24BGR : (uint32)destinationTag();
	const bool simple = isSimpleMatrix(_matrix);
	const uint32 pictureFormat = formatOfPicture();
	options.sameFormat32 = _destination.surface->format.bytesPerPixel == 4 && pictureFormat == destinationFormat;
	const uint indexedDepth = target.isIndexed() ? target.depth : 0;
	const bool byQuickDraw = simple && stretchedByQuickDraw(_manager.capabilities().version(), _mode, _matrix, _mask, pictureFormat, destinationFormat,
		indexedDepth, surface, landed);

	if (simple && drawsThroughMask(_mask, surface, landed) &&
			hasMaskedConverter(_manager.version(), pictureFormat, destinationFormat, indexedDepth)) {
		options.maskedConverter = true;

		// the converter that dithers for a device of 256 colours is the one that draws through a mask when there is one
		if (target.isIndexed() && (options.mode.mode & ~kModeDitherCopy) == kModeSrcCopy)
			options.maskedDither = true;
	}

	options.mirrorsByWalking = _description->format == MKTAG('r', 'a', 'w', ' ');

	// 3.0 copies what a codec decoded to the port through a mask with the bit that asks for a normal accuracy added to the transfer mode, which
	// no converter takes, so the copy is made by CopyBits
	const bool byModeBit = !atTarget && simple && _manager.version() < kVersion4_12 && _accuracy <= 0x200 && !_matte && target.isIndexed() && target.depth == 8 &&
		drawsThroughMask(_mask, surface, landed);
	const bool byAccuracy = byModeBit || (!atTarget && simple && leftToQuickDraw(_accuracy, _mode, _matrix, wanted, landed, target.isIndexed(), target.depth));

	if (atTarget || (simple && (matrixType(_matrix) <= kMatrixTranslate || byQuickDraw || (_mask && !surface.contains(dispatchRect()))))) {
		const Common::Rect target2 = landed;

		if (byQuickDraw || byAccuracy)
			options.path = kPathCopyBits;

		options.diffuseIndexed = options.path == kPathCopyBits && target.isIndexed() && target.depth == 8 && (options.mode.mode & kModeDitherCopy) != 0 &&
			(options.mode.mode & ~kModeDitherCopy) == kModeSrcCopy;

		// a run length picture of 16 bits that goes through a mask
		Region moved;
		int wrapped = -1;
		if (_description->format == MKTAG('r', 'l', 'e', ' ') && descriptionDataDepth(_description->video.depth) == 16 && !atTarget &&
				matrixType(_matrix) <= kMatrixTranslate && !options.matte && options.mode.isCopy() && drawsThroughMask(_mask, surface, target2)) {
			Region visible(Common::Rect(surface).findIntersectingRect(target2));
			if (options.clip)
				visible.intersectWith(*options.clip);

			if (shiftFirstRow(visible, surface, target2, moved, wrapped))
				options.clip = &moved;
		}

		// A raw picture of 32 bits that is made larger or smaller on a device of 256 colours is converted at its
		// own size, whole, with the converter that dithers (the dither counts from the first row and column of the
		// picture, and a picture that a matte cuts goes through the converter of a mask), and the indexes that it
		// makes are stretched, through the matte again
		if (!atTarget && matrixType(_matrix) >= kMatrixScale && !byQuickDraw && !byAccuracy && !source.isIndexed() && target.isIndexed() &&
				target.depth == 8 && _description->format == MKTAG('r', 'a', 'w', ' ') && descriptionDataDepth(_description->video.depth) == 32 &&
				options.mode.isCopy()) {
			Graphics::Surface indexes;
			indexes.create(wanted.width(), wanted.height(), Graphics::PixelFormat::createFormatCLUT8());
			memset(indexes.getPixels(), 0, (size_t)indexes.pitch * indexes.h);

			TransferTarget middle(indexes, 8, target.palette, target.paletteSize);
			TransferOptions first;
			first.mode = options.mode;
			first.matte = options.matte;
			first.matteOffset = options.matteOffset;
			first.raster = options.raster;
			first.maskedDither = options.maskedDither;
			transferRect(source, wanted, middle, Common::Rect(wanted.width(), wanted.height()), first, _manager.version());

			TransferOptions second = options;
			second.mode.mode &= ~kModeDitherCopy;
			second.maskedDither = false;
			second.matteOffset = Common::Point(options.matteOffset.x + wanted.left, options.matteOffset.y + wanted.top);
			transferRect(TransferSource(indexes, 8, target.palette, target.paletteSize), Common::Rect(wanted.width(), wanted.height()), target, target2,
				second, _manager.version());
			indexes.free();
		} else {
			transferRect(source, wanted, target, target2, options, _manager.version());
		}

		if (wrapped >= 0) {
			TransferOptions plain;
			plain.mode = options.mode;
			transferRect(source, Common::Rect(wanted.left + wrapped, wanted.top, wanted.left + wrapped + 1, wanted.top + 1), target,
				Common::Rect(surface.left, target2.top + 1, surface.left + 1, target2.top + 2), plain, _manager.version());
		}

		outcome.changed = target2;
	} else {
		// the devices of 1, 2 and 4 bits have no converters of the image compression manager: a
		// scale is drawn by CopyBits
		if ((target.isIndexed() && target.depth < 8 && isSimpleMatrix(_matrix) && matrixType(_matrix) >= kMatrixScale &&
			(_mode.mode & ~kModeDitherCopy) == kModeSrcCopy) || byAccuracy)
			options.path = kPathCopyBits;

		options.diffuseIndexed = options.path == kPathCopyBits && target.isIndexed() && target.depth == 8 && (options.mode.mode & kModeDitherCopy) != 0 &&
			(options.mode.mode & ~kModeDitherCopy) == kModeSrcCopy;

		Matrix moved = _matrix;
		matrixTranslate(moved, (Fixed)(-_destination.rect.left * 0x10000), (Fixed)(-_destination.rect.top * 0x10000));

		if (simple && matrixType(_matrix) >= kMatrixScale && _description->format == MKTAG('r', 'l', 'e', ' ') && options.smoothDouble &&
				!landed.isEmpty()) {
			// the codec of run length pictures scales by itself only when it doubles the picture: any other scale is made from the
			// picture that it decodes at its size, by a copy between the two rectangles, whose sizes are whole numbers of pixels
			transferRect(source, wanted, target, landed, options, _manager.version());
			outcome.changed = landed;
		} else {
			// every pixel of the destination takes the pixel that the inverse of the matrix names
			transferWarp(source, wanted, moved, target, options, _manager.version());
			Common::Rect bounds = wanted;
			transformRect(moved, bounds);
			outcome.changed = bounds;
		}
	}

	outcome.drew = true;
	return kNoErr;
}

ComponentResult DecompressionSequence::decompressFrame(const byte *data, uint32 size, uint32 flags, FrameOutcome &outcome) {
	return decompressFrame(data, size, flags, 0, outcome);
}

ComponentResult DecompressionSequence::decompressFrame(const byte *data, uint32 size, uint32 flags, int32 frameNumber, FrameOutcome &outcome) {
	// A frame that is only drawn again is not transcoded; any other is made into the frame of the
	// format that the codec decodes first, and what the transcoder made is freed after it
	if (!_transcoder || (flags & kFrameOnlyScreenUpdate))
		return decompressSample(data, size, flags, frameNumber, outcome);

	outcome = FrameOutcome();
	ImageTranscoderFrameParams transcoded;
	transcoded.data = data;
	transcoded.size = size;
	const ComponentResult made = _manager.components().call(_transcoder, kImageTranscoderTranscodeFrame, &transcoded);
	if (made != kNoErr)
		return made;

	const ComponentResult result = decompressSample(transcoded.result, transcoded.resultSize, flags, frameNumber, outcome);
	_manager.components().call(_transcoder, kImageTranscoderDisposeFrame, transcoded.result);
	return result;
}

ComponentResult DecompressionSequence::decompressSample(const byte *data, uint32 size, uint32 flags, int32 frameNumber, FrameOutcome &outcome) {
	outcome = FrameOutcome();

	if (!_instance)
		return kBadComponentInstance;

	if (flags & kFrameUseScreenBuffer)
		flags |= kFrameUseImageBuffer;

	if (frameNumber)
		_frameNumber = frameNumber;

	if (hasNothingToDraw(_matrix))
		return kCodecNothingToBlitErr;

	Progress progress(_observer);
	ComponentResult result = kNoErr;

	if (flags & kFrameOnlyScreenUpdate) {
		// the picture is decoded already: draw it again
		result = drawLayer(outcome);
	} else {
		// a frame that must not be drawn or that goes to the image buffer decodes through the
		// buffer, whatever the path of the sequence The picture of the codec is made for the first
		// frame that goes through it: the codec is told that all that it draws with is new
		int matched = -1;
		bool wentDirect = false;
		_newBuffer = 0;
		if (!_layerValid && !(flags & kFrameDontOffscreen) && !(_path == kPathDirect && goesDirect(flags, matched)))
			_newBuffer = kConditionNewImageBuffer | (kConditionAll & ~7u);

		if (!_negotiated)
			result = negotiate(_pending | _newBuffer | (_hasDecoded ? 0 : (uint32)kConditionFirstFrame) | catchUpCondition(flags), flags, data, size);

		if (result == kNoErr) {
			const bool direct = _path == kPathDirect && goesDirect(flags, matched);
			wentDirect = direct;
			if (direct) {
				// the codec is told that all that it draws with is new when the frames that went
				// through the picture of the sequence go straight now
				if (_hasDecoded && !_lastDirect)
					_pending |= kConditionAll & ~(uint32)kConditionFirstFrame;

				result = decodeDirect(data, size, flags, progress, outcome);
			} else if (!_bufferFormat) {
				result = (flags & kFrameDontOffscreen) ? (ComponentResult)kCodecWouldOffscreenErr : (ComponentResult)kMemFullErr;
			} else if (flags & kFrameDontOffscreen) {
				result = kCodecWouldOffscreenErr;
			} else {
				result = decodeIntermediate(data, size, flags, progress, outcome);
			}

			// what changed has been told to the codec
			if (result == kNoErr)
				_pending = 0;

		}

		_newBuffer = 0;

		_frameNumber++;
		if (result == kNoErr) {
			_hasDecoded = true;
			_lastDirect = wentDirect;
		}
	}

	if (progress.aborted() && result == kNoErr)
		result = kCodecAbortErr;

	if (_observer)
		_observer->frameCompleted(result, outcome.completion ? outcome.completion : kCompletionDone);

	return result;
}

ComponentResult DecompressionSequence::decompressFrame(const byte *data, uint32 size, uint32 flags, const FrameTime &when, FrameOutcome &outcome) {
	outcome = FrameOutcome();

	// a frame that is transcoded cannot be scheduled
	if (_transcoder || !(_wants.flags & (kIcmCanAsync | kIcmCanAsyncWhen)))
		return kCodecCantWhenErr;

	return decompressFrame(data, size, flags, outcome);
}

bool DecompressionSequence::appliesModeItself() const {
	return (_wants.flags & kIcmCanTransferMode) && !_mode.isCopy() && !buffersAtTarget();
}

bool DecompressionSequence::isEffect() const {
	return (_codec.info.formatFlags & kCodecFormatEffect) != 0;
}

bool DecompressionSequence::decodesDirect(uint32 frameFlags) const {
	int matched = -1;
	return _negotiated && _path == kPathDirect && goesDirect(frameFlags, matched);
}

void DecompressionSequence::rebuild() {
	_pending |= kConditionAll & ~(uint32)kConditionFirstFrame;
	_layerValid = false;
}

ComponentResult DecompressionSequence::flush() {
	if (!_instance)
		return kBadComponentInstance;

	const ComponentResult result = _manager.components().call(_instance, kImageCodecFlush, nullptr);
	_hasDecoded = false;
	_pending |= kConditionFirstFrame;
	_layerValid = false;
	return result;
}

bool DecompressionSequence::isEquivalent(const SampleDescription &other) {
	if (!_instance)
		return false;

	ImageCodecEquivalentParams params;
	params.first = _source;
	params.second = &other;
	if (_manager.components().call(_instance, kImageCodecIsImageDescriptionEquivalent, &params) != kNoErr || !params.equivalent)
		return false;

	// the colours of the data are part of the image
	DescriptionPalette first, second;
	const bool hasFirst = descriptionPalette(*_source, first);
	const bool hasSecond = descriptionPalette(other, second);
	if (hasFirst != hasSecond)
		return false;

	return !hasFirst || (first.colors == second.colors && memcmp(first.rgb, second.rgb, first.colors * 3) == 0);
}

} // End of namespace QuickTimeModern
