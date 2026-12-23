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

#ifndef GK3_VIDEO_G_AVI_MOVIE_H
#define GK3_VIDEO_G_AVI_MOVIE_H

#include "gk3/video/g_movie.h"

namespace Graphics {
struct Surface;
}

namespace Video {
class AVIDecoder;
}

namespace Gk3 {

class GSurface;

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

} // End of namespace Gk3

#endif // GK3_VIDEO_G_AVI_MOVIE_H
