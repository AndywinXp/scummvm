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

#ifndef GK3_INTERFACE_MOVIE_CONTROL_H
#define GK3_INTERFACE_MOVIE_CONTROL_H

#include "common/str.h"

#include "gk3/base/notify_targets.h"
#include "gk3/interface/control.h"

namespace Gk3 {

class ClassInfo;
class GMovie;

class MovieControl : public Control, public GNotifyTarget {
public:
	explicit MovieControl(const Point *position);
	explicit MovieControl(int dynamicCtor);
	~MovieControl() override;

	void update(uint32 now) override;
	void draw(int surface, const RectList *clip) override;
	void releaseResources() override;
	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;
	void onNotifyTarget(int code) override;

	void setMovie(const char *name, bool sizeToMovie);
	void setDeleteMovieOnStop(bool value);
	bool isStarted();
	bool isStopped();
	bool isPaused();
	void pause();
	void play(bool flag, Notify notify);
	void resume();
	void setTransparency(bool enabled, uint32 color);
	void setTransparent(bool enabled);
	void stopMovie();
	void openMovie();
	void applyTransparency();
	void releaseMovie();

	const Common::String &getMovieName() const { return _movieName; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(MovieControl *object, Persist *persist, int version);
	static MovieControl *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	static const Rect *pointerTo(const Rect &rect) { return &rect; }

	GMovie *_movie;
	Common::String _movieName;
	bool _sizeToMovie;
	bool _hasTransparency;
	uint32 _transparentColor;
	bool _deleteMovieOnStop;
	Notify _extNotify;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_MOVIE_CONTROL_H
