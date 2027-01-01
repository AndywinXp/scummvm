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

#ifndef VIDEO_QUICKTIME_MODERN_EFFECTS_H
#define VIDEO_QUICKTIME_MODERN_EFFECTS_H

#include "common/array.h"
#include "graphics/surface.h"

#include "video/quicktime/common/atom_container.h"
#include "video/quicktime/modern/icm.h"

namespace QuickTimeModern {

/**
 * The bit of the format flags of a codec that marks it as an effect: a video
 * track of the effect makes its picture from the pictures of other tracks.
 */
static const uint32 kCodecFormatEffect = 1u << 31;

/**
 * The bit of the format flags of a codec that says that it draws only what it
 * has to show and leaves the rest of the destination as it is: the picture of
 * its track hides nothing below it.
 */
static const uint32 kCodecFormatDrawsOver = 1u << 30;

/**
 * Where a frame of an effect is in time. All the times are in the time scale of
 * the movie.
 */
struct EffectTime {
	QuickTime::TimeValue value;           // The time of the movie, kept inside the frame.
	QuickTime::TimeValue virtualStart;    // Where the sample of the effect starts.
	QuickTime::TimeValue virtualDuration; // How long the sample lasts.
	QuickTime::TimeScale scale;
	QuickTime::Fixed rate;
	int32 frameNumber;

	EffectTime() : value(0), virtualStart(0), virtualDuration(0), scale(0), rate(0x10000), frameNumber(0) {}

	/** How far the time is into the sample. */
	QuickTime::TimeValue elapsed() const { return value - virtualStart; }
};

/**
 * What the track of an effect gives to the codec of the effect with each frame:
 * the time and the pictures of the sources.
 */
class EffectContext {
public:
	virtual ~EffectContext() {}

	virtual const EffectTime &frameTime() const = 0;

	/**
	 * The picture of a source at the time of the frame, scaled to the size of the
	 * effect and in the 32 bit format kPixel32BGRA.
	 *
	 * @param name    The name that the sample of the effect gives the source, which
	 *                the input map of the track binds to a track.
	 * @param width   The size of the picture that the effect makes.
	 * @return the picture; 0 when the source has none at this time
	 */
	virtual const Graphics::Surface *source(QuickTime::OSType name, int width, int height) = 0;
};

/**
 * What an effect renders: the parameters of its sample, the pictures of its
 * sources in the order of the sample, the time and the picture that it
 * writes.
 */
struct EffectFrame {
	const QuickTime::AtomContainer &parameters;
	const Common::Array<const Graphics::Surface *> &sources;
	const EffectTime &timing;
	Graphics::Surface &destination;   // 32 bit, in the format of kPixel32BGRA.
	QuickTime::Version version;

	EffectFrame(const QuickTime::AtomContainer &parametersOfSample, const Common::Array<const Graphics::Surface *> &pictures,
			const EffectTime &when, Graphics::Surface &picture, QuickTime::Version release) : parameters(parametersOfSample), sources(pictures),
			timing(when), destination(picture), version(release) {}
};

/**
 * The base of the effect codecs, {'imdc', effect}: the effect that the sample of
 * a video track names. The frame of an effect is made from the sources that the
 * sample lists ('src ' atoms), the time of the frame and the parameters that the
 * sample holds; the codec writes it in 32 bit pixels and the ICM draws it into
 * the movie as for any other codec.
 */
class EffectCodec : public ImageCodec {
public:
	/**
	 * @param name         The name of the effect.
	 * @param version      The release.
	 * @param sourceCount  How many sources the effect has.
	 */
	EffectCodec(const char *name, QuickTime::Version version, uint sourceCount);

	QuickTime::ComponentResult getCodecInfo(QuickTime::ComponentInstance *instance, QuickTime::CodecInfo &info) override;
	QuickTime::ComponentResult preDecompress(QuickTime::ComponentInstance *instance, const IcmFrame &frame, CodecWants &wants) override;
	QuickTime::ComponentResult bandDecompress(QuickTime::ComponentInstance *instance, const IcmFrame &frame, uint16 &completion) override;

protected:
	/**
	 * Make the picture of the effect.
	 *
	 * @return kNoErr, kCodecNothingToBlitErr when there is nothing to draw, or an
	 *         error
	 */
	virtual QuickTime::ComponentResult render(const EffectFrame &frame) = 0;

	QuickTime::Version version() const { return _version; }

private:
	Common::String _name;
	QuickTime::Version _version;
	uint _sourceCount;
};

/**
 * The parameter of an effect that is a 32 bit number the sample gives, or that
 * changes with the time of the effect: a fixed value, a tween of the sample, or
 * a change from a value to another over the whole effect.
 *
 * @param frame      The frame of the effect: the atoms of its sample and the time.
 * @param type       The type of the atom that holds the parameter.
 * @param tweenType  The kind of number that a change over the effect makes (a TweenType).
 * @param first      The value at the start when the sample does not have the parameter.
 * @param last       The value at the end then.
 * @return the value at the time of the frame
 */
int32 effectNumberParameter(const EffectFrame &frame, QuickTime::OSType type, uint32 tweenType, int32 first, int32 last);

/** The same for a parameter that is a 16.16 number. */
QuickTime::Fixed effectFixedParameter(const EffectFrame &frame, QuickTime::OSType type, QuickTime::Fixed first, QuickTime::Fixed last);

EffectCodec *createDissolveEffect(QuickTime::Version version);
EffectCodec *createPushEffect(QuickTime::Version version);
EffectCodec *createSlideEffect(QuickTime::Version version);
EffectCodec *createBrightnessEffect(QuickTime::Version version);
EffectCodec *createSolarizeEffect(QuickTime::Version version);

/**
 * The codec of the vector pictures that the 'path' video tracks hold; it is not
 * an effect, it has no sources.
 */
ImageCodec *createCurveCodec(QuickTime::Version version);

/**
 * Register the codecs of the effects that the release has.
 *
 * @param manager  The manager; it owns the codecs.
 * @return how many were registered
 */
uint registerEffectCodecs(QuickTime::ComponentManager &manager, QuickTime::Version version);

} // End of namespace QuickTimeModern

#endif
