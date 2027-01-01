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

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The frames that the queue of 4.1.2 and 5.02 decodes ahead of the one on show at most: its pool of frames holds at least 30
const uint kMaxFramesAhead = 30;

// The look-ahead is an eighth of a second of media at the speed of play
const int kLookAheadShift = 3;

// The biggest picture that a sample description is trusted with: a side that a 16 bit rectangle holds and 64 million pixels
const uint kMaxPictureSide = 32767;
const uint32 kMaxPicturePixels = 64 * 1024 * 1024;

// A video track whose header names no graphics mode and no opcolor copies with dithering and the opcolor at half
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
	explicit VideoHandlerComponent(bool asyncQueue) : _asyncQueue(asyncQueue) {}

	MediaHandler *createHandler() override {
		VideoQueue *queue = _asyncQueue ? static_cast<VideoQueue *>(new AsyncVideoQueue()) : static_cast<VideoQueue *>(new SyncVideoQueue());
		return new VideoMediaHandler(queue);
	}

private:
	bool _asyncQueue;
};

} // End of anonymous namespace

// The queue of 4.1.2 and 5.02

void AsyncVideoQueue::prime(TimeValue mediaTime, Fixed rate) {
	// Play starts from the time that it is prepared at: what was decoded for another one is dropped
	_ahead.clear();
}

void AsyncVideoQueue::setRate(Fixed rate) {
	// What was decoded ahead for one direction is of no use to the other
	if ((rate < 0) != (_rate < 0))
		_ahead.clear();

	_rate = rate;
}

uint AsyncVideoQueue::service(TimeValue mediaTime) {
	// A delta frame cannot be decoded before the one that it follows, so only a forward play looks ahead
	if (!_client || _rate <= 0 || _timeScale <= 0 || !_client->canDecodeAhead())
		return 0;

	int32 last = _ahead.empty() ? _client->decodedSample() : _ahead.back();
	if (last < 0)
		return 0;

	const TimeValue reach = mediaTime + (TimeValue)(((int64)_timeScale * _rate) >> (16 + kLookAheadShift));
	uint decoded = 0;

	while (decoded < kMaxFramesAhead) {
		TimeValue start = 0;
		const int32 next = _client->sampleAfter(last, start);
		if (next < 0 || start > reach)
			break;

		if (_client->decodeAhead(next) != kNoErr)
			break;

		_ahead.push_back(next);
		last = next;
		decoded++;
	}

	return decoded;
}

bool AsyncVideoQueue::take(int32 sample) {
	for (uint i = 0; i < _ahead.size(); i++) {
		if (_ahead[i] == sample) {
			// The frames before it were left behind
			for (uint j = 0; j <= i; j++)
				_ahead.remove_at(0);

			return true;
		}
	}

	return false;
}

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
	explicit IcmDecoder(VideoMediaHandler &handler) : _handler(handler), _last(nullptr) {}

	ComponentResult decodeFrame(uint32 sample, uint32 descriptionId, const Common::Array<byte> &data, bool draw, Layer *target) override;
	ComponentResult redrawFrame(uint32 sample, Layer *target) override;
	void reset() override;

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

		DrawState() : surface(nullptr), width(0), height(0), palette(nullptr), paletteSize(0), depth(0), hasMask(false), matte(nullptr) {
			matrixIdentity(matrix);
		}
	};

	struct Slot {
		Common::ScopedPtr<DecompressionSequence> sequence;
		DrawState applied;   // What the sequence draws with now.
		Matrix appliedMatrix;
		bool hasMask;        // Whether the sequence has a mask.
		Region mask;         // The region that the sequence points at as its mask.

		Slot() : hasMask(false) {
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

	bool describe(Layer *target, DrawState &state);
	Slot *slotFor(uint32 descriptionId, const DrawState &state, ComponentResult &error);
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

	// The layer of a track is in the coordinates of the track and shows through the clip, the matte and the mode of the track when it is put into the
	// movie; the movie and the layer that the tracks share are drawn into at once
	const bool ownLayer = target && target != compositor.composite();

	state.surface = surface.surfacePtr();
	state.width = surface.w;
	state.height = surface.h;
	state.format = surface.format;
	state.rect = _handler.boundsOf(target);

	if (compositor.display().isIndexed()) {
		state.palette = ownLayer ? target->palette() : compositor.palette();
		state.paletteSize = compositor.display().paletteSize();
		state.depth = compositor.display().depth;
	}

	// A track of no size, or one that a rectangle cannot hold, shows nothing
	const int trackWidth = fixRound(host.trackInfo().width);
	const int trackHeight = fixRound(host.trackInfo().height);
	if (trackWidth <= 0 || trackHeight <= 0)
		return false;

	state.matrix = _handler.drawMatrix();
	state.track = Common::Rect(0, 0, trackWidth, trackHeight);

	if (!ownLayer && host.displayClip()) {
		state.hasMask = true;
		state.mask = *host.displayClip();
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
	return destination;
}

bool VideoMediaHandler::IcmDecoder::sameDestination(const DrawState &first, const DrawState &second) {
	return first.surface == second.surface && first.width == second.width && first.height == second.height && first.format == second.format &&
		first.rect == second.rect && first.palette == second.palette && first.paletteSize == second.paletteSize && first.depth == second.depth;
}

// The picture of a sample goes to the rectangle of the track, and the track goes where its matrix puts it
Matrix VideoMediaHandler::IcmDecoder::matrixOf(const DrawState &state, const SampleDescription &description) {
	Matrix matrix;
	matrixFromRects(matrix, Common::Rect(0, 0, description.video.width, description.video.height), state.track);
	matrixConcat(state.matrix, matrix);
	return matrix;
}

// Whether the clip of the track takes away anything of the picture: a clip that covers all of it limits nothing, and a sequence that has a
// mask draws through a layer, which a codec that writes the destination itself is spared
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

VideoMediaHandler::IcmDecoder::Slot *VideoMediaHandler::IcmDecoder::slotFor(uint32 descriptionId, const DrawState &state, ComponentResult &error) {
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

	// An open sequence that decodes this description as well serves it, as the pictures of the samples of both go through one codec
	for (uint i = 0; i < _slots.size(); i++) {
		if (_slots[i]->sequence->isEquivalent(*description)) {
			Entry entry;
			entry.descriptionId = descriptionId;
			entry.slot = _slots[i];
			_entries.push_back(entry);
			return _slots[i].get();
		}
	}

	// The sequence is begun with all that it draws with, so that the codec is asked what it wants once
	MediaHost &host = _handler.host();
	Common::SharedPtr<Slot> slot(new Slot());
	const Matrix matrix = matrixOf(state, *description);
	SequenceSetup setup;
	setup.matrix = matrix;
	setup.mode = state.mode;
	setup.matte = state.matte;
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
	slot->applied = state;
	slot->appliedMatrix = matrix;
	_slots.push_back(slot);

	Entry entry;
	entry.descriptionId = descriptionId;
	entry.slot = slot;
	_entries.push_back(entry);
	return slot.get();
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

	slot.applied = state;
	slot.appliedMatrix = matrix;
}

ComponentResult VideoMediaHandler::IcmDecoder::decodeFrame(uint32 sample, uint32 descriptionId, const Common::Array<byte> &data, bool draw, Layer *target) {
	DrawState state;
	if (!describe(target, state))
		return kCodecNothingToBlitErr;

	ComponentResult error = kNoErr;
	Slot *slot = slotFor(descriptionId, state, error);
	if (!slot)
		return error;

	configure(*slot, state);

	// A frame that is not drawn builds the picture that the next one is a delta of; the codec counts the samples from 1
	FrameOutcome outcome;
	const uint32 flags = draw ? 0 : (uint32)(kFrameNoScreenUpdate | kFrameCatchUp);
	error = slot->sequence->decompressFrame(data.data(), data.size(), flags, (int32)sample + 1, outcome);
	_last = error == kNoErr && outcome.usedImageBuffer ? slot : nullptr;

	// A picture drawn straight into the movie tells it what changed; the movie puts the picture of a layer in itself
	if (error == kNoErr && draw && outcome.drew && !target) {
		Common::Rect changed = outcome.changed;
		changed.translate(state.rect.left, state.rect.top);
		_handler.host().compositor().damage(changed);
	}

	return error;
}

ComponentResult VideoMediaHandler::IcmDecoder::redrawFrame(uint32 sample, Layer *target) {
	if (!_last)
		return kCodecUnimpErr;

	DrawState state;
	if (!describe(target, state))
		return kCodecNothingToBlitErr;

	configure(*_last, state);

	FrameOutcome outcome;
	const ComponentResult error = _last->sequence->decompressFrame(nullptr, 0, kFrameOnlyScreenUpdate, outcome);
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

/**
 * What the queue asks of the handler.
 */
class VideoMediaHandler::QueueBridge : public VideoQueueClient {
public:
	explicit QueueBridge(VideoMediaHandler &handler) : _handler(handler) {}

	bool canDecodeAhead() const override { return _handler._decoder && _handler._decoder->canDecodeAhead(); }

	int32 decodedSample() const override { return _handler._decodedSample; }

	int32 sampleAfter(int32 sample, TimeValue &start) const override {
		SampleSource &samples = _handler.host().samples();
		const int32 next = sample + 1;
		TimeValue duration = 0;
		if (next < 0 || (uint32)next >= samples.sampleCount() || !samples.sampleTiming((uint32)next, start, duration))
			return -1;

		return next;
	}

	ComponentResult decodeAhead(int32 sample) override { return _handler.decodeOne((uint32)sample, false, nullptr); }

private:
	VideoMediaHandler &_handler;
};

VideoMediaHandler::VideoMediaHandler(VideoQueue *queue) : _queue(queue), _shownSample(-1), _decodedSample(-1) {
}

VideoMediaHandler::~VideoMediaHandler() {
}

ComponentResult VideoMediaHandler::initialize(MediaHost &host, const MediaInit &init) {
	const uint32 capabilities = kHandlerHasSpatial | kHandlerCanClip | kHandlerCanMatte | kHandlerCanTransferMode | kHandlerCanHandleComplexMatrix;
	setCapabilities(capabilities, capabilities);

	const ComponentResult error = GenericMediaHandler::initialize(host, init);
	if (error != kNoErr)
		return error;

	if (!_decoder)
		_decoder.reset(new IcmDecoder(*this));

	_bridge.reset(new QueueBridge(*this));
	_queue->attach(_bridge.get(), init.mediaTimeScale);
	return kNoErr;
}

ComponentResult VideoMediaHandler::setActive(bool active) {
	if (!active) {
		// A movie that is not active lets go of its decoders: the next time starts at a key frame
		_queue->flush();
		if (_decoder)
			_decoder->reset();

		_decodedSample = -1;
		_shownSample = -1;
	}

	return GenericMediaHandler::setActive(active);
}

ComponentResult VideoMediaHandler::setRate(Fixed rate) {
	_queue->setRate(rate);
	return GenericMediaHandler::setRate(rate);
}

ComponentResult VideoMediaHandler::preroll(TimeValue movieTime, Fixed rate) {
	_queue->prime(isInitialized() ? host().movieToMediaTime(movieTime) : -1, rate);
	return kNoErr;
}

void VideoMediaHandler::timeJumped() {
	// What was decoded ahead is of no use at another time; what the decoder holds stays, and a forward seek inside a key interval goes on from it
	_queue->flush();
	GenericMediaHandler::timeJumped();
}

void VideoMediaHandler::endOfMedia() {
	_queue->flush();
	_shownSample = -1;
}

// One sample: its bytes through the decoder
ComponentResult VideoMediaHandler::decodeOne(uint32 sample, bool draw, Layer *target) {
	SampleSource &samples = host().samples();
	Common::Array<byte> data;
	ComponentResult error = samples.read(sample, data);
	if (error != kNoErr)
		return error;

	error = _decoder->decodeFrame(sample, samples.descriptionId(sample), data, draw, target);
	if (error == kNoErr)
		_decodedSample = (int32)sample;

	return error;
}

// The samples from the key frame, or from the one after the sample that the decoder is at, to the sample, in order: only the last one is drawn
ComponentResult VideoMediaHandler::decodeThrough(uint32 sample, Layer *target) {
	uint32 key = 0;
	if (!host().samples().syncAtOrBefore(sample, key))
		return kNoErr;

	// The frame that the decoder holds is shown again, as after a change of the matrix or the clip: it is drawn, not decoded again
	if ((int32)sample == _decodedSample && _decoder->redrawFrame(sample, target) == kNoErr)
		return kNoErr;

	// A sample after the one decoded last, in the same interval of key frames, is a delta of it; any other time starts at the key frame
	uint32 first = key;
	if (_decodedSample >= (int32)key && _decodedSample < (int32)sample) {
		first = (uint32)_decodedSample + 1;
	} else {
		_queue->flush();
	}

	for (uint32 current = first; current <= sample; current++) {
		const ComponentResult error = decodeOne(current, current == sample, target);
		if (error == kCodecNothingToBlitErr)
			return kNoErr;

		if (error != kNoErr)
			return error;
	}

	return kNoErr;
}

ComponentResult VideoMediaHandler::idle(TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) {
	result = 0;

	const int32 sample = sampleAt(mediaTime);
	if (sample < 0 || !_decoder)
		return kNoErr;

	if (flags & kTaskReportOnly) {
		if (sample != _shownSample)
			result |= kResultDue;

		return kNoErr;
	}

	bool shown = false;
	if (_queue->take(sample)) {
		// Decoded before its time: it is shown now
		if (_decoder->showFrame((uint32)sample, target) == kNoErr) {
			shown = true;
		} else {
			// The decoder cannot show it: the sample is decoded again from its key frame
			_queue->flush();
			_decoder->reset();
			_decodedSample = -1;
		}
	}

	if (!shown) {
		const ComponentResult error = decodeThrough((uint32)sample, target);
		if (error != kNoErr)
			return error;

		// A frame that had nothing visible to draw leaves the picture as it was
		if (_decodedSample != sample)
			return kNoErr;
	}

	_shownSample = sample;
	result |= kResultDrew;
	_queue->service(mediaTime);
	return kNoErr;
}

MediaHandlerComponent *createVideoHandlerComponent(const MediaServices &services) {
	return new VideoHandlerComponent(services.capabilities->has(kCapAsyncVideoQueue));
}

} // End of namespace QuickTimeModern
