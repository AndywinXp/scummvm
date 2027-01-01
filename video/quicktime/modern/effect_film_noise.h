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

#ifndef VIDEO_QUICKTIME_MODERN_EFFECT_FILM_NOISE_H
#define VIDEO_QUICKTIME_MODERN_EFFECT_FILM_NOISE_H

#include "video/quicktime/modern/effects.h"

namespace QuickTimeModern {

/**
 * What one instance of the film noise effect remembers: the generator of its random numbers and the
 * scratches, which live on from one frame to the next. The marks are made with the generator, so the
 * pictures depend on what the instance has drawn before.
 */
class FilmNoiseState {
public:
	explicit FilmNoiseState(QuickTime::Version version);

	/**
	 * Make a frame: the source toned as the sample says, then the dust, the hairs and the scratches.
	 */
	QuickTime::ComponentResult render(const EffectFrame &frame);

private:
	// The parameters of the sample
	struct Parameters {
		int32 dustDensity;
		int32 dustSize;
		int32 scratchDensity;
		int32 scratchDuration;
		int32 scratchWidth;
		int32 hairDensity;
		int32 hairLength;
		int32 fade;
		bool dust;
		bool scratches;
		bool hair;
	};

	static const int kMaxScratches = 25;
	static const int kFramesOfAStoppedMovie = 256;

	// One vertical scratch, drawn at every frame while it lives
	struct Scratch {
		byte shade;
		int32 x;
		int32 life;      // Frames to go; the scratch is made again when this is 0 or less.
		int32 length;    // Rows that are drawn.
		int32 width;     // Columns in addition to the first one.
		int32 drift;     // Rows over which the scratch moves sideways; 0 for a straight one.
		int16 driftSign;

		Scratch() : shade(0), x(0), life(0), length(0), width(0), drift(0), driftSign(0) {}
	};

	QuickTime::Version _version;
	uint32 _seed;
	int32 _scratchCount;
	bool _started;
	Scratch _scratches[kMaxScratches];
	QuickTime::Fixed _fadeMatrix[6];

	Parameters readParameters(const EffectFrame &frame);
	void setFadeMatrix(int32 fade);
	void passTheFramesOfAStoppedMovie(const Graphics::Surface &out, int width, int height, const Parameters &parameters);

	void tone(const Graphics::Surface &source, Graphics::Surface &out, int width, int height, int32 fade);
	void tone16(const Graphics::Surface &source, Graphics::Surface &out, int width, int height, int32 fade);
	void drawDust(Graphics::Surface &out, int width, int height, const Parameters &parameters);
	void drawHair(Graphics::Surface &out, int width, int height, const Parameters &parameters);
	void drawScratches(Graphics::Surface &out, int width, int height, const Parameters &parameters);
	void drawScratch(Graphics::Surface &out, int width, int height, Scratch &scratch);

	/** The next number of the generator, from -32767 to 32767. */
	int16 nextNumber();

	/**
	 * A number from 0 up to and including the limit (0 for a limit that is not
	 * positive).
	 */
	int16 draw(int16 limit);
};

/**
 * The effect that makes its source look like an old film ('fmns'): the picture is toned (grey, sepia, or
 * with its colours reduced or boosted) and then dust, hairs and scratches are drawn over it. Each instance has a
 * state of its own.
 */
class FilmNoiseEffect : public EffectCodec {
public:
	explicit FilmNoiseEffect(QuickTime::Version version);
	~FilmNoiseEffect() override;

	void close(QuickTime::ComponentInstance *instance) override;
	QuickTime::ComponentResult bandDecompress(QuickTime::ComponentInstance *instance, const IcmFrame &frame, uint16 &completion) override;

protected:
	QuickTime::ComponentResult render(const EffectFrame &frame) override;
	void pixelFormats(QuickTime::OSType destination, Common::Array<QuickTime::OSType> &list) const override;

private:
	struct Entry {
		QuickTime::ComponentInstance *instance;
		FilmNoiseState *state;
	};

	Common::Array<Entry> _states;
	FilmNoiseState *_current;
};

} // End of namespace QuickTimeModern

#endif
