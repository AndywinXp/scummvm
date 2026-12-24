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

#ifndef GK3_VIDEO_G_MOVIE_H
#define GK3_VIDEO_G_MOVIE_H

#include "common/scummsys.h"

#include "gk3/base/geometry_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/graphics/g_resource.h"

namespace Graphics {
struct Surface;
}

namespace Video {
class AVIDecoder;
class BinkDecoder;
}

namespace Gk3 {

class GSurface;
class Persist;
class RectList;

class GMovie : public GResource {
public:
	enum MovieType {
		kTypeNone = 0,
		kTypeAvi = 1,
		kTypeBink = 2
	};

	enum MovieFlags {
		kFlagStarted = 1,
		kFlagPaused = 2,
		kFlagPlayFlag = 4,
		kFlagStretched = 8,
		kFlagTransparent = 0x10
	};

	explicit GMovie(const char *name);
	~GMovie() override;

	const char *getTypeName() override;
	int load() override;
	int unload() override;
	int unlock() override;

	virtual bool openMovie(const char *name) = 0;
	virtual void closeMovie() = 0;
	virtual void startPlayback() = 0;
	virtual void pausePlayback() = 0;
	virtual void resumePlayback() = 0;
	virtual bool advanceFrame() = 0;
	virtual void drawFrame(int surface, const RectList *clip) = 0;
	virtual void stopPlayback() = 0;
	virtual void getMovieSize(Point *size) = 0;
	virtual void applyTransparency(bool enabled, const uint32 *colorKey) = 0;
	virtual void getPlaybackTimesMs(int32 *playedMs, int32 *totalMs) = 0;
	virtual void setDestRect(const Rect *rect);

	void setNotify(const Notify *notify);
	void setTransparency(bool enabled, uint32 color);
	void play(bool flag, const Notify *notify);
	void stop(bool sendNotify);
	void pause();
	void resume();
	void getPlaybackTimes(int32 *playedMs, int32 *totalMs);
	bool update();
	void draw(int surface, const RectList *clip);

	int getType() const { return _type; }
	uint32 getFlags() const { return _flags; }
	const Rect &getDestRect() const { return _destRect; }
	bool isStretchAllowed() const { return _stretchAllowed; }

	static GMovie *createMovie(const char *name);
	static bool persistMovie(Persist *persist, const char *name, GMovie **movie);

protected:
	int _type;
	uint32 _flags;
	Notify _notify;
	Rect _destRect;
	bool _stretchAllowed;
};

class GAviMovie : public GMovie {
public:
	explicit GAviMovie(const char *name);
	~GAviMovie() override;

	bool openMovie(const char *name) override;
	void closeMovie() override;
	void startPlayback() override;
	void pausePlayback() override;
	void resumePlayback() override;
	bool advanceFrame() override;
	void drawFrame(int surface, const RectList *clip) override;
	void stopPlayback() override;
	void getMovieSize(Point *size) override;
	void applyTransparency(bool enabled, const uint32 *colorKey) override;
	void getPlaybackTimesMs(int32 *playedMs, int32 *totalMs) override;

private:
	void copyFrameToSurface(const Graphics::Surface *frame);

	Video::AVIDecoder *_decoder;
	GSurface *_surface;
};

class GBinkMovie : public GMovie {
public:
	explicit GBinkMovie(const char *name);
	~GBinkMovie() override;

	bool openMovie(const char *name) override;
	void closeMovie() override;
	void startPlayback() override;
	void pausePlayback() override;
	void resumePlayback() override;
	bool advanceFrame() override;
	void drawFrame(int surface, const RectList *clip) override;
	void stopPlayback() override;
	void getMovieSize(Point *size) override;
	void applyTransparency(bool enabled, const uint32 *colorKey) override;
	void getPlaybackTimesMs(int32 *playedMs, int32 *totalMs) override;

	void setScaleMode(int mode);

private:
	void createStretchSurface();
	void copyFrameToSurface(GSurface *surface, const Point *origin, const Graphics::Surface *frame);

	Video::BinkDecoder *_decoder;
	GSurface *_frameSurface;
	int _scaleMode;
	bool _frameReady;
	int32 _playedFrames;
};

} // End of namespace Gk3

#endif // GK3_VIDEO_G_MOVIE_H
