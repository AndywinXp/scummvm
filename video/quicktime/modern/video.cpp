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

#include "video/quicktime/modern/video.h"

#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/timebase.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The biggest picture that a sample description is trusted with: a side that a 16 bit rectangle
// holds and 64 million pixels
const uint kMaxPictureSide = 32767;
const uint32 kMaxPicturePixels = 64 * 1024 * 1024;

// The accuracy of a sequence that the movie asks to play at normal or high quality
const uint32 kNormalAccuracy = 512;
const uint32 kHighAccuracy = 1024;

// The frames of a sequence that keep their interlaced fields apart
const uint32 kFrameInterlaceUpdate = 1 << 11;

// A video track whose header names no graphics mode and no opcolor copies with dithering and the
// opcolor at half
GraphicsMode defaultMode(const GraphicsMode &track) {
	GraphicsMode mode = track;
	if (mode.mode == kModeSrcCopy && !mode.opColor[0] && !mode.opColor[1] && !mode.opColor[2]) {
		mode.mode = kModeDitherCopy;
		mode.opColor[0] = mode.opColor[1] = mode.opColor[2] = 0x8000;
	}

	return mode;
}

bool sameMode(const GraphicsMode &first, const GraphicsMode &second) {
	return first.mode == second.mode && first.opColor[0] == second.opColor[0] && first.opColor[1] == second.opColor[1] &&
		first.opColor[2] == second.opColor[2];
}

class VideoHandlerComponent : public MediaHandlerComponent {
public:
	explicit VideoHandlerComponent(Version version) : _version(version) {}

	MediaHandler *createHandler() override { return new VideoMediaHandler(_version); }

private:
	Version _version;
};

} // End of anonymous namespace

/**
 * The decoder of the handler: a decompression sequence of the ICM for each
 * sample description, drawing into the surface or the layer that the task gives.
 *
 * A sequence is begun the first time one of its descriptions is decoded, and
 * serves every description that its codec takes for the same one. What the
 * sequence draws with (the destination, the matrix that takes the picture of
 * the sample to the track and the track to the movie, the clip of the track,
 * the graphics mode) is given to it again whenever it differs from what it had
 * for the frame before.
 */
class VideoMediaHandler::IcmDecoder : public FrameDecoder {
public:
	explicit IcmDecoder(VideoMediaHandler &handler) : _handler(handler), _last(nullptr), _temporal(true) {}

	ComponentResult decodeFrame(uint32 sample, uint32 descriptionId, const Common::Array<byte> &data, uint32 flags, Layer *target,
		DecodedFrame &frame) override;
	ComponentResult prepare(uint32 descriptionId, const Common::Array<byte> &data, Layer *target) override;
	ComponentResult redrawFrame(uint32 flags, Layer *target) override;
	bool temporalCodec() const override { return _temporal; }
	void reset() override;

	void setAccuracy(uint32 accuracy) override;

private:
	struct DrawState {
		Graphics::Surface *surface;
		int width;
		int height;
		Graphics::PixelFormat format;
		Common::Rect rect;       // The area of the movie that the first pixel of the surface stands for.
		const byte *palette;
		uint paletteSize;
		uint8 depth;
		Matrix matrix;           // From the track to the destination.
		Common::Rect track;      // The rectangle of the track: the picture of a sample is scaled to it.
		bool hasMask;
		Region mask;
		const Matte *matte;
		GraphicsMode mode;
		bool offscreen;          // The layer is the picture that the track gives to sprites.
		uint16 extraColumns;     // The columns and rows that the layer holds past the picture of the track.
		uint16 extraRows;

		DrawState() : surface(nullptr), width(0), height(0), palette(nullptr), paletteSize(0), depth(0), hasMask(false), matte(nullptr),
				offscreen(false), extraColumns(0),
				extraRows(0) {
			matrixIdentity(matrix);
		}
	};

	struct Slot {
		Common::ScopedPtr<DecompressionSequence> sequence;
		DrawState applied;   // What the sequence draws with now.
		Matrix appliedMatrix;
		bool hasMask;        // Whether the sequence has a mask.
		Region mask;         // The region that the sequence points at as its mask.
		bool shown;          // Its picture was drawn again after the last frame that it decoded.
		bool drawn;          // A frame that it decoded was drawn.

		Slot() : hasMask(false), shown(false), drawn(false) {
			matrixIdentity(appliedMatrix);
		}
	};

	struct Entry {
		uint32 descriptionId;
		Common::SharedPtr<Slot> slot;
	};

	VideoMediaHandler &_handler;
	Common::Array<Entry> _entries;
	Common::Array<Common::SharedPtr<Slot> > _slots;
	Slot *_last;   // The slot whose sequence holds the picture of the frame decoded last; null when the frame went straight to the destination.
	bool _temporal; // Whether the codec of the sequence used last has frames that depend on the ones before.

	bool describe(Layer *target, DrawState &state);
	Slot *slotFor(uint32 descriptionId, const DrawState &state, const Common::Array<byte> &data, ComponentResult &error);
	void configure(Slot &slot, const DrawState &state);
	static IcmDestination destinationOf(const DrawState &state);
	static bool sameDestination(const DrawState &first, const DrawState &second);
	static Matrix matrixOf(const DrawState &state, const SampleDescription &description);
	static bool clipLimits(const DrawState &state, const Matrix &matrix, const SampleDescription &description);
};

bool VideoMediaHandler::IcmDecoder::describe(Layer *target, DrawState &state) {
	MediaHost &host = _handler.host();
	Compositor &compositor = host.compositor();
	Graphics::ManagedSurface &surface = _handler.surfaceOf(target);
	if (surface.w <= 0 || surface.h <= 0)
		return false;

	// The layer of a track is in the coordinates of the track and shows through the clip, the matte
	// and the mode of the track when it is put into the movie; the movie and the layer that the
	// tracks share are drawn into at once
	const bool ownLayer = target && target != compositor.composite();
	state.offscreen = ownLayer && _handler.feedsImages();

	state.surface = surface.surfacePtr();
	state.width = surface.w;
	state.height = surface.h;
	state.format = surface.format;
	state.rect = _handler.boundsOf(target);

	if (compositor.display().isIndexed() && !(ownLayer && surface.format.bytesPerPixel != 1)) {
		state.palette = ownLayer ? target->palette() : compositor.palette();
		state.paletteSize = compositor.display().paletteSize();
		state.depth = compositor.display().depth;
	} else if (ownLayer && surface.format.bytesPerPixel == 1) {
		// the layer of an indexed track on a display of full colour holds the indices of the track
		state.palette = target->palette();
		state.paletteSize = 256;
		state.depth = 8;
	}

	// A track of no size, or one that a rectangle cannot hold, shows nothing
	const int trackWidth = fixRound(host.trackInfo().width);
	const int trackHeight = fixRound(host.trackInfo().height);
	if (trackWidth <= 0 || trackHeight <= 0)
		return false;

	state.matrix = _handler.drawMatrix();
	state.track = Common::Rect(0, 0, trackWidth, trackHeight);
	if (ownLayer)
		_handler.feedExtension(state.extraColumns, state.extraRows);

	// The picture is drawn through the clip that the track gave the handler last, not the one the track has now
	if (!ownLayer && _handler._hasClip) {
		state.hasMask = true;
		state.mask = _handler._clip;
	}

	state.mode = defaultMode(ownLayer ? GraphicsMode() : host.graphicsMode());
	if (!ownLayer && host.matte() && !host.matte()->isEmpty())
		state.matte = host.matte();

	return true;
}

IcmDestination VideoMediaHandler::IcmDecoder::destinationOf(const DrawState &state) {
	IcmDestination destination;
	destination.surface = state.surface;
	destination.rect = state.rect;
	destination.palette = state.palette;
	destination.paletteSize = state.paletteSize;
	destination.depth = state.depth;
	destination.offscreen = state.offscreen;
	return destination;
}

bool VideoMediaHandler::IcmDecoder::sameDestination(const DrawState &first, const DrawState &second) {
	return first.surface == second.surface && first.width == second.width && first.height == second.height && first.format == second.format &&
		first.rect == second.rect && first.palette == second.palette && first.paletteSize == second.paletteSize && first.depth == second.depth &&
		first.offscreen == second.offscreen;
}

// The picture of a sample goes to the rectangle of the track, and the track goes where its matrix
// puts it
Matrix VideoMediaHandler::IcmDecoder::matrixOf(const DrawState &state, const SampleDescription &description) {
	Matrix matrix;
	matrixFromRects(matrix, Common::Rect(0, 0, description.video.width, description.video.height), state.track);
	matrixConcat(state.matrix, matrix);
	return matrix;
}

// Whether the clip of the track takes away anything of the picture: a clip that covers all of it
// limits nothing, and a sequence that has a mask draws through a layer, which a codec that writes
// the destination itself is spared
bool VideoMediaHandler::IcmDecoder::clipLimits(const DrawState &state, const Matrix &matrix, const SampleDescription &description) {
	if (!state.hasMask)
		return false;

	Common::Rect picture(0, 0, description.video.width, description.video.height);
	transformRect(matrix, picture);
	if (picture.isEmpty() || !picture.isValidRect())
		return false;

	Region uncovered(picture);
	uncovered.subtract(state.mask);
	return !uncovered.isEmpty();
}

VideoMediaHandler::IcmDecoder::Slot *VideoMediaHandler::IcmDecoder::slotFor(uint32 descriptionId, const DrawState &state, const Common::Array<byte> &data,
		ComponentResult &error) {
	for (uint i = 0; i < _entries.size(); i++) {
		if (_entries[i].descriptionId == descriptionId)
			return _entries[i].slot.get();
	}

	const SampleDescription *description = _handler.host().samples().table().description(descriptionId);
	if (!description || description->video.width == 0 || description->video.height == 0) {
		error = kBadImageDescription;
		return nullptr;
	}

	// A description may name a picture that no memory holds: the picture is not made
	if (description->video.width > kMaxPictureSide || description->video.height > kMaxPictureSide ||
			(uint32)description->video.width * description->video.height > kMaxPicturePixels) {
		error = kMemFullErr;
		return nullptr;
	}

	// An open sequence that decodes this description as well serves it, as the pictures of the
	// samples of both go through one codec
	for (uint i = 0; i < _slots.size(); i++) {
		if (_slots[i]->sequence->isEquivalent(*description)) {
			Entry entry;
			entry.descriptionId = descriptionId;
			entry.slot = _slots[i];
			_entries.push_back(entry);
			return _slots[i].get();
		}
	}

	// The sequence is begun with all that it draws with, so that the codec is asked what it wants
	// once
	MediaHost &host = _handler.host();
	Common::SharedPtr<Slot> slot(new Slot());
	const Matrix matrix = matrixOf(state, *description);
	SequenceSetup setup;
	setup.matrix = matrix;
	setup.mode = state.mode;
	setup.matte = state.matte;
	setup.data = data.data();
	setup.dataSize = data.size();
	if (clipLimits(state, matrix, *description)) {
		// The sequence keeps the pointer, so the region that it points at is the slot's own
		slot->mask = state.mask;
		slot->hasMask = true;
		setup.mask = &slot->mask;
	}

	DecompressionSequence *sequence = host.icm().beginSequence(*description, destinationOf(state), host.compositor(), setup, error);
	if (!sequence)
		return nullptr;

	slot->sequence.reset(sequence);
	if (_handler.playHints() & kHintHighQuality)
		sequence->setAccuracy(kHighAccuracy);

	slot->applied = state;
	slot->appliedMatrix = matrix;
	_slots.push_back(slot);

	Entry entry;
	entry.descriptionId = descriptionId;
	entry.slot = slot;
	_entries.push_back(entry);
	return slot.get();
}

void VideoMediaHandler::IcmDecoder::setAccuracy(uint32 accuracy) {
	for (uint i = 0; i < _slots.size(); i++)
		_slots[i]->sequence->setAccuracy(accuracy);
}

// Tell a sequence what it draws with, when that is not what it had for the frame before
void VideoMediaHandler::IcmDecoder::configure(Slot &slot, const DrawState &state) {
	DecompressionSequence &sequence = *slot.sequence;
	const Matrix matrix = matrixOf(state, sequence.description());

	if (!sameDestination(slot.applied, state))
		sequence.setDestination(destinationOf(state));

	if (!matrixEqual(slot.appliedMatrix, matrix))
		sequence.setMatrix(matrix);

	const bool limited = clipLimits(state, matrix, sequence.description());
	if (slot.hasMask != limited || (limited && slot.mask != state.mask)) {
		// The sequence keeps the pointer, so the region that it points at is the slot's own
		slot.mask = state.mask;
		slot.hasMask = limited;
		sequence.setMask(limited ? &slot.mask : nullptr);
	}

	if (!sameMode(slot.applied.mode, state.mode))
		sequence.setTransferMode(state.mode);

	if (slot.applied.matte != state.matte)
		sequence.setMatte(state.matte);

	sequence.setPictureExtension(state.extraColumns, state.extraRows);
	slot.applied = state;
	slot.appliedMatrix = matrix;
}

ComponentResult VideoMediaHandler::IcmDecoder::decodeFrame(uint32 sample, uint32 descriptionId, const Common::Array<byte> &data, uint32 flags, Layer *target,
		DecodedFrame &frame) {
	frame = DecodedFrame();

	DrawState state;
	if (!describe(target, state))
		return kCodecNothingToBlitErr;

	ComponentResult error = kNoErr;
	Slot *slot = slotFor(descriptionId, state, data, error);
	if (!slot)
		return error;

	configure(*slot, state);
	_temporal = slot->sequence->isTemporal();
	if (slot->sequence->isEffect())
		slot->sequence->setEffectContext(_handler._effectSources.get());

	// The first frame that goes through the picture of a sequence that drew nothing yet, after its
	// picture was drawn again, makes the picture again: it is not the one that the sequence drew
	// the last frame into. 4.1.2 and 5.02 do not do that for a frame that is not a key frame, which
	// depends on the picture that is gone: the frame is refused, and the next key frame makes it.
	if (slot->shown && !slot->drawn && !slot->sequence->decodesDirect(flags) && !(flags & kFrameDontOffscreen)) {
		slot->shown = false;
		slot->sequence->rebuild();
		if (_handler._version >= kVersion4_12 && (flags & kFrameNotKey) && slot->sequence->needsKeyFrameToRebuild())
			return kCodecWouldOffscreenErr;
	}

	// The codec is given the number of the sample counted from 1
	FrameOutcome outcome;
	error = slot->sequence->decompressFrame(data.data(), data.size(), flags, (int32)sample, outcome);
	frame.usedImageBuffer = error == kNoErr && outcome.usedImageBuffer;
	frame.completion = error == kNoErr ? outcome.completion : 0;
	frame.sequenceSensitive = slot->sequence->isSequenceSensitive();
	if (error == kNoErr) {
		slot->shown = false;
		if (!(flags & (kFrameNoScreenUpdate | kFrameOnlyScreenUpdate)))
			slot->drawn = true;
	}

	_last = frame.usedImageBuffer ? slot : nullptr;

	// A picture drawn straight into the movie tells it what changed; the movie puts the picture of
	// a layer in itself
	if (error == kNoErr && outcome.drew && !(flags & kFrameNoScreenUpdate) && !target) {
		Common::Rect changed = outcome.changed;
		changed.translate(state.rect.left, state.rect.top);
		_handler.host().compositor().damage(changed);
	}

	return error;
}

ComponentResult VideoMediaHandler::IcmDecoder::prepare(uint32 descriptionId, const Common::Array<byte> &data, Layer *target) {
	DrawState state;
	if (!describe(target, state))
		return kCodecNothingToBlitErr;

	ComponentResult error = kNoErr;
	Slot *slot = slotFor(descriptionId, state, data, error);
	if (!slot)
		return error;

	configure(*slot, state);
	_temporal = slot->sequence->isTemporal();
	return kNoErr;
}

ComponentResult VideoMediaHandler::IcmDecoder::redrawFrame(uint32 flags, Layer *target) {
	if (!_last)
		return kCodecUnimpErr;

	DrawState state;
	if (!describe(target, state))
		return kCodecNothingToBlitErr;

	configure(*_last, state);

	FrameOutcome outcome;
	const ComponentResult error = _last->sequence->decompressFrame(nullptr, 0, kFrameOnlyScreenUpdate, outcome);
	if (error == kNoErr)
		_last->shown = true;

	if (error == kNoErr && outcome.drew && !target) {
		Common::Rect changed = outcome.changed;
		changed.translate(state.rect.left, state.rect.top);
		_handler.host().compositor().damage(changed);
	}

	return error;
}

void VideoMediaHandler::IcmDecoder::reset() {
	_last = nullptr;
	_entries.clear();
	_slots.clear();
}


VideoMediaHandler::VideoMediaHandler(Version version) : _version(version), _target(nullptr), _drawnSample(0), _referenceSample(0), _decodeOrder(0),
		_drawnTime(-1), _hasClip(false), _windowStart(0), _windowEnd(0), _temporalCodec(true), _queueNeedsReset(false),
		_updateOnTimeChange(false), _updateOnNextIdle(false), _requireSyncSample(false),
		_stoppedAfterForward(false), _taskRate(0),
		_lastTaskTime(0), _forward(true), _frameStep(0), _decodeLead(0), _serviceMode(1), _queueLead(0), _allKeyFrames(false), _codecFlags(0),
		_prerollRate(0), _prerolling(false), _prerollTime(0), _primedTime(-1), _poolSize(30), _nextId(0), _queuedTime(-1), _queuedMediaTime(-1),
		_isEffect(false), _drawsOver(false), _isEffectSource(false), _frames(*this), _effectTime(-1), _inTask(false), _taskFlags(0), _taskTime(0), _serviceSerial(0) {
	_edit.index = -1;
	_edit.start = -1;
	_edit.end = -1;
}

VideoMediaHandler::~VideoMediaHandler() {
}

ComponentResult VideoMediaHandler::initialize(MediaHost &host, const MediaInit &init) {
	uint32 capabilities = kHandlerHasSpatial | kHandlerCanClip | kHandlerCanMatte | kHandlerCanTransferMode | kHandlerCanHandleComplexMatrix;

	// The picture of an effect changes with the time of the movie whatever the sample is
	_isEffect = findEffect(host);
	_isEffectSource = findEffectSource(host);
	_drawsOver = findDrawsOver(host);
	if (_isEffect)
		capabilities |= kHandlerWantsTime;

	setCapabilities(capabilities, capabilities | kHandlerWantsTime);

	const ComponentResult error = GenericMediaHandler::initialize(host, init);
	if (error != kNoErr)
		return error;

	if (!_decoder)
		_decoder.reset(new IcmDecoder(*this));

	// The queue looks a second of the movie ahead, at the speed of play
	_forward = init.effectiveRate >= 0;
	_trackMatrix = init.displayMatrix;
	_queueLead = (TimeValue)convertTimeScale(1000, 1000, init.movieTimeScale);
	_serviceMode = 1;

	const SampleTable &table = host.samples().table();
	_allKeyFrames = table.syncSamples.empty() || table.syncSamples.size() == host.samples().sampleCount();
	sizeQueue();
	return kNoErr;
}

ComponentResult VideoMediaHandler::setActive(bool active) {
	if (!active) {
		// A movie that is not active lets go of its decoders: the next time starts at a key frame
		flushQueue();
		if (_decoder)
			_decoder->reset();

		markQueueDirty();
	}

	return GenericMediaHandler::setActive(active);
}

ComponentResult VideoMediaHandler::setRate(Fixed newRate) {
	const Fixed previous = rate();
	if (_version >= kVersion5_02 && previous == newRate)
		return kNoErr;

	const ComponentResult error = GenericMediaHandler::setRate(newRate);

	// A turn of the direction drops what was queued for the other one; so does a stop from a
	// reverse play. 5.02 drops it at every change of a rate that is not zero and keeps it at a stop
	if (_version >= kVersion5_02) {
		if (newRate && previous)
			flushQueue();
	} else if (!(newRate && !previous) && (previous < 0) != (newRate < 0)) {
		flushQueue();
	}

	_stoppedAfterForward = !newRate && _taskRate > 0;
	_forward = newRate >= 0;

	const Fixed speed = newRate < 0 ? -newRate : newRate;
	_frameStep = fixMul(host().movieTimeScale(), speed);

	// The header of a video media has the flag that says that it is not led; the library does not
	// keep the header
	_decodeLead = 0;

	_serviceMode = fixMul(_queueLead, speed);
	if (!_serviceMode)
		_serviceMode = 1;

	return error;
}

// A seek is being prepared: the queue is made for the time and the rate that play will start at
ComponentResult VideoMediaHandler::preroll(TimeValue movieTime, Fixed prerollRate) {
	if (!isInitialized())
		return kNoErr;

	if (activeStart() < 0 || (activeStart() > movieTime && prerollRate < 0) || (activeEnd() < movieTime && prerollRate >= 0)) {
		flushQueue();
		return kNoErr;
	}

	const Fixed step = fixMul(host().movieTimeScale(), prerollRate);
	_prerollTime = movieTime;
	_prerollRate = prerollRate;
	_prerolling = true;
	flushQueue();

	_forward = prerollRate >= 0;
	fetchAndQueue(movieTime, step < 0 ? -step : step, true);
	_forward = rate() >= 0;
	_primedTime = movieTime;
	return kNoErr;
}

// The second pass of the preroll: the decoder is brought up to the sample that the time asks for
void VideoMediaHandler::prerollDone() {
	if (isInitialized() && _decoder && activeStart() >= 0) {
		// 5.02 prepares a reverse play at the sample before the time
		TimeValue seekTime = _prerollTime;
		if (_version >= kVersion5_02 && _prerollRate < 0 && seekTime > 0)
			seekTime--;

		const TimeValue mediaTime = host().movieToMediaTime(seekTime);
		const int32 sample = mediaTime < 0 ? 0 : sampleNumberAt(mediaTime);
		if (sample) {
			_target = drawTarget();
			primeDecoder(sample);
			_target = nullptr;
		}
	}

	_prerollTime = 0;
	_prerolling = false;
}

void VideoMediaHandler::primeDecoder(int32 sample) {
	SampleSource &samples = host().samples();
	Common::Array<byte> data;
	if (samples.read((uint32)sample - 1, data) != kNoErr || _decoder->prepare(samples.descriptionId((uint32)sample - 1), data, _target) != kNoErr)
		return;

	_temporalCodec = _decoder->temporalCodec();

	// A sample that is not a key frame is reached by decoding the ones before it, as references:
	// nothing is drawn
	bool exact = false;
	if (resolveSampleWindow(sample, _windowStart, _windowEnd, exact) && !exact) {
		if (_drawnSample != sample && _drawnSample - sample != 1 && _referenceSample != sample &&
				decodeCurrentFrame(sample, _prerollTime, false, false, nullptr) != kNoErr)
			return;
	}

	int32 id = firstEntry();
	while (id >= 0 && entryOf(id)->displayTime < _prerollTime)
		id = nextOf(id);

	for (; id >= 0; id = previousOf(id)) {
		QueueEntry *queued = entryOf(id);
		if (queued->displayTime <= _prerollTime) {
			queued->completed = true;
			queued->submitted = true;
		}
	}

	_queueNeedsReset = false;
}

// The time of the movie was set: what was queued for the time before is of no use, the decoder
// keeps what it holds, and a forward seek inside a key interval goes on from it
void VideoMediaHandler::timeJumped() {
	// A jump that is told after the preroll for the same time has nothing to drop: the queue is the
	// one that the preroll made for it
	if (_primedTime >= 0 && !_queue.empty() && host().timeBase().getTime(host().movieTimeScale()) == _primedTime)
		return;

	GenericMediaHandler::timeJumped();
	if (isInitialized())
		rebaseQueue();
}

void VideoMediaHandler::setPlayHints(uint32 hints, uint32 mask) {
	GenericMediaHandler::setPlayHints(hints, mask);

	const uint32 merged = playHints();
	if (mask & kHintUseScreenBuffer) {
		if (merged & kHintUseScreenBuffer)
			_codecFlags |= kFrameUseImageBuffer;
		else
			_codecFlags &= ~(uint32)kFrameUseImageBuffer;
	}

	if (mask & kHintAllowInterlace) {
		if (merged & kHintAllowInterlace)
			_codecFlags |= kFrameInterlaceUpdate;
		else
			_codecFlags &= ~kFrameInterlaceUpdate;
	}

	// Another quality is another picture
	if (mask & kHintHighQuality) {
		if (_decoder)
			_decoder->setAccuracy((merged & kHintHighQuality) ? kHighAccuracy : kNormalAccuracy);

		_drawnSample = 0;
		_referenceSample = 0;
	}
}

// What was drawn is drawn again when the matrix or the clip of the track is another one than the
// last; the movie says that they may have changed
void VideoMediaHandler::displayStateChanged(bool matrix, bool clip) {
	GenericMediaHandler::displayStateChanged(matrix, clip);

	bool changed = false;
	if (matrix && !matrixEqual(_trackMatrix, host().displayMatrix())) {
		_trackMatrix = host().displayMatrix();
		changed = true;
	}

	if (clip) {
		const Region *now = host().displayClip();
		if (now ? (!_hasClip || _clip != *now) : _hasClip) {
			_hasClip = now != nullptr;
			if (now)
				_clip = *now;

			changed = true;
		}
	}

	if (changed)
		markQueueDirty();
}

void VideoMediaHandler::graphicsModeChanged() {
	GenericMediaHandler::graphicsModeChanged();
	markQueueDirty();
}

void VideoMediaHandler::trackEdited() {
	GenericMediaHandler::trackEdited();
	forgetEdit();
}

void VideoMediaHandler::forgetEdit() {
	_edit = EditSpan();
	_edit.index = -1;
	_edit.start = -1;
	_edit.end = -1;
	_drawnTime = -1;
	flushQueue();
}

ComponentResult VideoMediaHandler::idle(TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) {
	result = 0;
	if (!_decoder || _isEffectSource)
		return kNoErr;

	_target = target;
	ComponentResult error;
	if (_inTask) {
		error = runTask(_taskFlags, _taskTime, result);

		// A force that the movie did not give asks, for a movie that stands, for the picture again
		// (what UpdateMovie asks for): what the playback holds stays. A movie that plays draws its
		// pictures anyway.
		if (error == kNoErr && rate() == 0 && (flags & kTaskForce) && !(_taskFlags & kTaskForce) && !(flags & kTaskReportOnly) && !(result & kResultDrew) &&
				!(_version >= kVersion4_12 && timeOutsideTrack()))
			error = repaint(host().movieToMediaTime(_taskTime), target, result);
	} else
		error = updateSample(mediaTime, target, result);

	_target = nullptr;
	return error;
}

// The sample that the movie asks to see again is made with a decoder of its own, from its key
// frame, so that the decoder of the task goes on from where it was
ComponentResult VideoMediaHandler::updateSample(TimeValue mediaTime, Layer *target, uint32 &result) {
	const int32 sample = sampleNumberAt(mediaTime);
	if (!sample)
		return kNoErr;

	// The picture of an effect is made again for the time of the movie
	if (_isEffect) {
		EffectTime time;
		if (!effectTime(host().timeBase().getTime(host().movieTimeScale()), sample, time))
			return kNoErr;

		const ComponentResult error = drawEffect(sample, time);
		if (error == kNoErr)
			result |= kResultDrew;

		return error;
	}

	SampleSource &samples = host().samples();
	uint32 key = 0;
	if (!samples.syncAtOrBefore((uint32)sample - 1, key))
		return kNoErr;

	IcmDecoder decoder(*this);
	for (uint32 current = key; current + 1 <= (uint32)sample; current++) {
		Common::Array<byte> data;
		ComponentResult error = samples.read(current, data);
		if (error != kNoErr)
			return error;

		const bool last = current + 1 == (uint32)sample;
		DecodedFrame frame;
		const uint32 flags = last ? 0 : (uint32)(kFrameNoScreenUpdate | kFrameCatchUp);
		error = decoder.decodeFrame(current + 1, samples.descriptionId(current), data, flags, target, frame);
		if (error == kCodecNothingToBlitErr)
			return kNoErr;

		if (error != kNoErr)
			return error;
	}

	result |= kResultDrew;
	return kNoErr;
}

MediaHandlerComponent *createVideoHandlerComponent(const MediaServices &services) {
	return new VideoHandlerComponent(services.version);
}

} // End of namespace QuickTimeModern
