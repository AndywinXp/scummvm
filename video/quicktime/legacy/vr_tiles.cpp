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

#include "video/quicktime/legacy/vr_tiles.h"

#include "common/ptr.h"
#include "common/util.h"

#include "video/quicktime/common/timemap.h"
#include "video/quicktime/legacy/media.h"
#include "video/quicktime/legacy/output.h"
#include "video/quicktime/legacy/runtime.h"
#include "video/quicktime/legacy/timebase.h"
#include "video/quicktime/legacy/video.h"

namespace QuickTimeLegacy {

namespace {

// The depth of the display whose frames have the pixel format of a tile: 8 for indices, 15 and 16
// for the two kinds of 16 bit words, 32 for the others (a picture of three bytes is made from one
// of four)
uint depthOf(const Graphics::PixelFormat &format) {
	if (format.bytesPerPixel == 1)
		return 8;

	if (format.bytesPerPixel == 2)
		return format.gBits() == 6 ? 16 : 15;

	return 32;
}

void storePixel(byte *out, int bytesPerPixel, uint32 value) {
	if (bytesPerPixel == 2) {
		WRITE_UINT16(out, (uint16)value);
	} else if (bytesPerPixel == 4) {
		WRITE_UINT32(out, value);
	} else {
#ifdef SCUMM_LITTLE_ENDIAN
		out[0] = (byte)value;
		out[1] = (byte)(value >> 8);
		out[2] = (byte)(value >> 16);
#else
		out[0] = (byte)(value >> 16);
		out[1] = (byte)(value >> 8);
		out[2] = (byte)value;
#endif
	}
}

} // End of anonymous namespace

/**
 * The movie as a video player sees it: the options with the display of the
 * run, the output that the player draws into, the data and the time that the
 * decoder sets for each tile.
 */
class VrTileDecoder::Run : public MediaHost {
public:
	Run(LegacyRuntime &runtime, const QuickTime::MovieInfo &info, const QuickTime::TrackInfo &track, Common::SeekableReadStream *stream, uint depth) :
			_runtime(runtime), _options(runtime.options()), _stream(stream), _output(displayOf(_options, depth)), _timeBase(runtime.math()),
			_trackId(track.id), _depth(depth) {
		_options.display = displayOf(runtime.options(), depth);
		_state.timeScale = info.timeScale;
		_state.duration = (TimeValue)info.duration;
		_state.activeStart = 0;
		_state.activeEnd = (TimeValue)info.duration;

		const int width = (int)(((uint32)track.width + 0x8000) >> 16);
		const int height = (int)(((uint32)track.height + 0x8000) >> 16);
		const Common::Rect box(width, height);

		_output.setBox(box);
		if (_output.surface().empty())
			_output.surface().create(box.width(), box.height(), _output.display().frameFormat());

		_video.reset(new VideoMedia(*this, info, track));
		_video->setBox(box);
	}

	uint32 trackId() const { return _trackId; }
	uint depth() const { return _depth; }
	VideoMedia *video() { return _video.get(); }

	const Graphics::Surface &show(TimeValue time) {
		_state.movieTime = time;
		_state.now = _runtime.timeSource().millis();
		_video->update();
		return _output.surface().rawSurface();
	}

	QuickTime::Version version() const override { return _runtime.version(); }
	const Options &options() const override { return _options; }
	const FixMath &math() const override { return _runtime.math(); }
	QuickTime::ComponentManager &components() override { return _runtime.components(); }
	Common::SeekableReadStream *dataStream() override { return _stream; }
	MovieOutput &output() override { return _output; }
	Clock &timeSource() override { return _runtime.timeSource(); }
	PlayState playState() const override { return _state; }
	const MovieTimeBase &timeBase() const override { return _timeBase; }
	void setError(int32 error) override {}

private:
	// The display of a depth that shows the tiles: indices of the palette of the movie, or the
	// colours of the depth
	static QuickTime::DisplayModel displayOf(const Options &options, uint depth) {
		QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(depth);
		display.paletteMode = depth == 8 ? QuickTime::DisplayModel::kPaletteMovie : QuickTime::DisplayModel::kPaletteSystem;
		display.dither = options.display.dither;
		return display;
	}

	LegacyRuntime &_runtime;
	Options _options;
	Common::SeekableReadStream *_stream;
	MovieOutput _output;
	MovieTimeBase _timeBase;
	PlayState _state;
	uint32 _trackId;
	uint _depth;
	Common::ScopedPtr<VideoMedia> _video;
};

VrTileDecoder::VrTileDecoder(LegacyRuntime &runtime, const QuickTime::MovieInfo &info, Common::SeekableReadStream *stream) :
		_runtime(runtime), _info(info), _stream(stream) {
}

VrTileDecoder::~VrTileDecoder() {
	for (uint i = 0; i < _runs.size(); i++)
		delete _runs[i];
}

VrTileDecoder::Run *VrTileDecoder::runFor(const QuickTime::TrackInfo &track, uint depth) {
	for (uint i = 0; i < _runs.size(); i++) {
		if (_runs[i]->trackId() == track.id && _runs[i]->depth() == depth)
			return _runs[i];
	}

	Run *run = new Run(_runtime, _info, track, _stream, depth);
	_runs.push_back(run);
	return run;
}

bool VrTileDecoder::decodeTile(uint32 trackId, uint32 sample, const Graphics::PixelFormat &format, Graphics::ManagedSurface &tile) {
	const QuickTime::TrackInfo *track = _info.trackById(trackId);
	if (!track || format.bytesPerPixel < 1 || format.bytesPerPixel > 4)
		return false;

	Run *run = runFor(*track, depthOf(format));
	if (!run->video())
		return false;

	// The player draws the frame that the movie shows at a time: the time at which the sample
	// starts
	const QuickTime::FrameSchedule &schedule = run->video()->schedule();
	int32 time = -1;
	for (uint32 i = 0; i < schedule.count() && time < 0; i++) {
		if (schedule.record(i).sample == sample && !schedule.isHidden(i))
			time = schedule.record(i).start;
	}

	if (time < 0)
		return false;

	const Graphics::Surface &frame = run->show(time);
	if (frame.w <= 0 || frame.h <= 0)
		return false;

	tile.create(frame.w, frame.h, format);

	for (int y = 0; y < frame.h; y++) {
		for (int x = 0; x < frame.w; x++) {
			byte *out = (byte *)tile.getBasePtr(x, y);

			if (format.bytesPerPixel == 1) {
				*out = *(const byte *)frame.getBasePtr(x, y);
				continue;
			}

			byte red, green, blue;
			frame.format.colorToRGB(frame.getPixel(x, y), red, green, blue);
			storePixel(out, format.bytesPerPixel, format.RGBToColor(red, green, blue));
		}
	}

	return true;
}

} // End of namespace QuickTimeLegacy
