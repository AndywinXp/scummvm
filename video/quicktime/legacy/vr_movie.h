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

#ifndef VIDEO_QUICKTIME_LEGACY_VR_MOVIE_H
#define VIDEO_QUICKTIME_LEGACY_VR_MOVIE_H

#include "common/ptr.h"
#include "common/stream.h"
#include "graphics/managed_surface.h"

#include "video/quicktime/runtime.h"
#include "video/quicktime/vr/host_cursor.h"
#include "video/quicktime/vr/player.h"

namespace QuickTimeLegacy {

class LegacyMovie;
class LegacyRuntime;
class VrTileDecoder;

/**
 * A movie of QuickTime VR in the legacy releases: the player of the movie, and
 * what the host sees of it as a movie.
 *
 * A panorama has no picture of the movie to play: its tracks hold the tiles of
 * the image, which the player decodes. The movie is the picture of the view, as
 * big as the view, drawn when the player says that it is out of date, and it
 * does not move in time.
 *
 * An object is the frames of a video track and the player says which of them
 * the view shows. The movie lies over an ordinary movie of the engine, which
 * plays the track and keeps everything that a movie has (the sound, the
 * controller, the calls of time): the player moves the time of that movie to
 * the frame of the view, and the mouse goes to the player before it goes to the
 * movie.
 *
 * The player acts when the runtime runs a task, one step at every task.
 */
class VrLegacyMovie : public QuickTime::Movie {
public:
	/**
	 * Make the movie of a panorama of the first file format.
	 *
	 * @param stream   The data of the movie; the movie takes it only when it is
	 *                 made.
	 * @param dispose  Whether the movie deletes the stream when it goes.
	 * @return the movie, 0 when the player cannot be made: the stream stays the
	 *         caller's
	 */
	static VrLegacyMovie *openPanorama(LegacyRuntime &runtime, Common::SeekableReadStream *stream, DisposeAfterUse::Flag dispose,
		const Common::SharedPtr<QuickTime::MovieInfo> &info);

	/**
	 * Put the player of an object, or of the navigation controller, over a
	 * movie that plays its frames.
	 *
	 * @param movie    The movie of the frames; the runtime keeps it, it goes
	 *                 after this one.
	 * @param kind     kPlayerLegacyObject or kPlayerNavigation.
	 * @return the movie, 0 when the player cannot be made
	 */
	static VrLegacyMovie *openObject(LegacyRuntime &runtime, LegacyMovie &movie, const Common::SharedPtr<QuickTime::MovieInfo> &info,
		QuickTimeVr::PlayerKind kind);

	~VrLegacyMovie() override;

	/** The movie that plays the frames of an object, 0 for a panorama. */
	LegacyMovie *frames() const { return _frames; }

	/** What the runtime does at every task: the player acts. */
	void task();

	// QuickTime::Movie
	Common::Rect box() const override;
	void setBox(const Common::Rect &box) override;
	void setMatrix(const QuickTime::Matrix &matrix) override;
	QuickTime::TimeScale timeScale() const override;
	QuickTime::TimeValue duration() const override;
	QuickTime::TimeValue getCurrentTime() const override;
	void setCurrentTime(QuickTime::TimeValue time) override;
	QuickTime::Fixed rate() const override;
	void setRate(QuickTime::Fixed rate) override;
	void start() override;
	void stop() override;
	bool isDone() const override;
	void setLoop(QuickTime::LoopMode mode) override;
	void setActiveSegment(QuickTime::TimeValue start, QuickTime::TimeValue duration) override;
	void preroll(QuickTime::TimeValue time, QuickTime::Fixed rate) override;
	void step(int32 frames) override;
	QuickTime::TimeValue nextInterestingTime(uint32 flags, QuickTime::TimeValue from, QuickTime::Fixed rate, QuickTime::TimeValue *duration) const override;
	void setPlayHints(uint32 flags, uint32 mask) override;
	void setActive(bool active) override;
	bool isActive() const override;
	int32 getSelection(QuickTime::TimeValue &start, QuickTime::TimeValue &duration) const override;
	int32 setSelection(QuickTime::TimeValue start, QuickTime::TimeValue duration) override;
	int32 status() const override;
	int16 volume() const override;
	void setVolume(int16 volume) override;
	Audio::AudioStream *audioStream() override;
	uint trackCount() const override;
	QuickTime::Track *track(uint index) override;
	bool needsRender() const override;
	const Graphics::Surface *render() override;
	bool paletteChanged() const override;
	const byte *palette() const override;
	void setControllerVisible(bool visible) override;
	bool controllerVisible() const override;
	Common::Rect controllerRect() const override;
	bool handleEvent(const Common::Event &event) override;
	void setManageCursor(bool manage) override { _hostCursor.setManaged(manage); }
	QuickTimeVr::Player *vr() override { return _player.get(); }

private:
	class Host;
	friend class Host;

	VrLegacyMovie(LegacyRuntime &runtime, LegacyMovie *frames, const Common::SharedPtr<QuickTime::MovieInfo> &info);

	bool startPlayer(Common::SeekableReadStream *stream, QuickTimeVr::PlayerKind kind);
	void findView();
	void viewChanged();
	void showFrame(const QuickTimeVr::ObjectFrame &frame);
	void cursorChanged(const QuickTimeVr::CursorRef &cursor);

	LegacyRuntime &_runtime;
	LegacyMovie *_frames;
	Common::SharedPtr<QuickTime::MovieInfo> _info;
	Common::DisposablePtr<Common::SeekableReadStream> _stream;
	Common::ScopedPtr<QuickTimeVr::MovieSource> _source;
	Common::ScopedPtr<VrTileDecoder> _tiles;
	Common::ScopedPtr<Host> _host;
	QuickTimeVr::HostCursor _hostCursor;
	Common::Rect _view;
	Graphics::ManagedSurface _picture;
	QuickTime::TimeValue _time;
	bool _stale;
	bool _active;
	bool _paletteReported;
	bool _keysSwitchedOn;
	int _modifiers;
	Common::ScopedPtr<QuickTimeVr::Player> _player;
};

} // End of namespace QuickTimeLegacy

#endif
