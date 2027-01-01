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
 * What the description of a source says about its fields, and how long its frame lasts: the
 * wipes of an interlaced source take the percent of each field at its own time.
 */
struct EffectFields {
	uint8 count;                      // 1, or 2 for a picture of two fields.
	uint8 detail;                     // How the fields are ordered, as the description says.
	QuickTime::TimeValue duration;    // How long the frame of the source lasts, 0 when it is not known.
	QuickTime::TimeScale scale;

	EffectFields() : count(1), detail(0), duration(0), scale(0) {}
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

	/**
	 * The same picture in a pixel format that the effect chose for its
	 * destination: the source is converted to it by the ICM, with its dither,
	 * the way it converts for a display of that format.
	 *
	 * @param format  A PixelFormatTag that has a surface format of the host,
	 *                kPixel32BGRA for the picture of source().
	 * @return the picture; 0 when the source has none at this time or the
	 *         context cannot make the format
	 */
	virtual const Graphics::Surface *sourceInFormat(QuickTime::OSType name, int width, int height, QuickTime::OSType format);

	/**
	 * The fields of the frame that a source shows at the time of the frame.
	 *
	 * @return false when the source has no frame or the context does not know
	 */
	virtual bool sourceFields(QuickTime::OSType name, EffectFields &fields);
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
	Graphics::Surface &destination;   // In the pixel format below.
	QuickTime::Version version;
	uint32 accuracy;                  // The accuracy of the sequence, 512 being the normal one.
	QuickTime::OSType format;         // The PixelFormatTag of the destination and of the sources.
	EffectFields fields;              // The fields of the first source.
	const byte *palette;              // The colours of a destination of 8 bits, red green and blue bytes; 0 for the others.
	uint paletteSize;

	EffectFrame(const QuickTime::AtomContainer &parametersOfSample, const Common::Array<const Graphics::Surface *> &pictures,
			const EffectTime &when, Graphics::Surface &picture, QuickTime::Version release, uint32 sequenceAccuracy,
			QuickTime::OSType pixelFormat = kPixel32BGRA, const EffectFields &firstSourceFields = EffectFields(), const byte *colors = nullptr,
			uint colorCount = 0) : parameters(parametersOfSample), sources(pictures), timing(when), destination(picture), version(release),
			accuracy(sequenceAccuracy), format(pixelFormat), fields(firstSourceFields), palette(colors), paletteSize(colorCount) {}
};

/**
 * The base of the effect codecs, {'imdc', effect}: the effect that the sample of
 * a video track names. The frame of an effect is made from the sources that the
 * sample lists ('src ' atoms), the time of the frame and the parameters that the
 * sample holds; the codec writes it in the pixel format that it chose for the
 * display (32 bit pixels unless pixelFormats() says otherwise) and the ICM draws
 * it into the movie as for any other codec.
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

	/**
	 * The pixel formats that the effect writes for a destination, best first. The
	 * ICM takes the first one that it can convert and gives the effect its
	 * sources and its picture in that format (EffectFrame::format); the
	 * picture is then drawn into the destination as it is, or converted when
	 * the format is not the one of the destination.
	 *
	 * The effects that have kernels for one format only keep the 32 bit
	 * pixels of this default, and the ICM converts their picture.
	 *
	 * @param destination  The PixelFormatTag of the destination: the display, or
	 *                     the picture of a nested effect. The depth for an
	 *                     indexed destination.
	 * @param list         The formats are appended.
	 */
	virtual void pixelFormats(QuickTime::OSType destination, Common::Array<QuickTime::OSType> &list) const;

	/**
	 * The pixel format of the sources for a format of the destination. The
	 * sources are made in the format of the picture, except for a picture of 24
	 * bits: its sources are 32 bit ones.
	 */
	virtual QuickTime::OSType sourceFormat(QuickTime::OSType destination) const {
		return destination == kPixel24BGR ? (QuickTime::OSType)kPixel32BGRA : destination;
	}

	QuickTime::Version version() const { return _version; }

	/**
	 * Whether the effect writes the alpha byte of its pixels itself. Otherwise the
	 * picture is made opaque after render().
	 */
	virtual bool writesAlpha() const { return false; }

private:
	Common::String _name;
	QuickTime::Version _version;
	uint _sourceCount;
};

/**
 * The formats that a component of the original lists for a destination: the
 * destination itself when the component draws in it, otherwise the formats of
 * the component's own order, so that a display of 8 bits or less, or a
 * format that the component has no kernel for, gets a picture in a format that
 * the ICM then converts.
 *
 * No format of 16 bits is listed for a destination of 24 bits: the ICM has no
 * conversion from one to the other and takes the next format of the list.
 *
 * 4.1.2 and 5.02 name a 24 bit destination by the byte order of the display of
 * the original (kPixel24BGR); 3.0 names it by its depth, which no component
 * writes.
 *
 * @param version      The release.
 * @param destination  The PixelFormatTag of the destination.
 * @param supported    The formats that the component writes, terminated by 0.
 * @param fallback     The formats that it asks for any other destination, in
 *                     order, terminated by 0.
 * @param list         The formats are appended.
 */
void effectPixelFormatList(QuickTime::Version version, QuickTime::OSType destination, const QuickTime::OSType *supported,
	const QuickTime::OSType *fallback, Common::Array<QuickTime::OSType> &list);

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

/**
 * Whether a parameter that is a 32 bit number can be read: it is not in the sample (it then
 * changes over the effect), or it is a tween, or it is a number of the right size. For
 * anything else the original stops the frame.
 */
bool effectNumberParameterIsValid(const EffectFrame &frame, QuickTime::OSType type);

/**
 * A number parameter and whether the sample gave it in a form that the effect
 * accepts.
 */
struct EffectNumber {
	int32 value;
	bool valid;
};

/**
 * The same as effectNumberParameter() for an effect that reads its numbers one after the other. An
 * atom that is neither a tween nor a number of 4 bytes is not valid: the effect stops reading there
 * and draws nothing, except for the last parameter, which then holds the bytes of the atom as a
 * number of the byte order of the host (the missing ones are 0).
 */
EffectNumber effectNumberParameterChecked(const EffectFrame &frame, QuickTime::OSType type, uint32 tweenType, int32 first, int32 last);

/** The same for a parameter that is a 16.16 number. */
QuickTime::Fixed effectFixedParameter(const EffectFrame &frame, QuickTime::OSType type, QuickTime::Fixed first, QuickTime::Fixed last);

/**
 * The square root of a number as the Toolbox makes it: the result is 2^15 times the root.
 */
int32 effectFracSqrt(uint32 value);

EffectCodec *createDissolveEffect(QuickTime::Version version);
EffectCodec *createPushEffect(QuickTime::Version version);
EffectCodec *createSlideEffect(QuickTime::Version version);
EffectCodec *createBrightnessEffect(QuickTime::Version version);
EffectCodec *createSolarizeEffect(QuickTime::Version version);
EffectCodec *createChromaKeyEffect(QuickTime::Version version);
EffectCodec *createAlphaGainEffect(QuickTime::Version version);
EffectCodec *createAlphaCompositorEffect(QuickTime::Version version);
EffectCodec *createGradientWipeEffect(QuickTime::Version version);
EffectCodec *createImplodeEffect(QuickTime::Version version);
EffectCodec *createExplodeEffect(QuickTime::Version version);
EffectCodec *createRgbBalanceEffect(QuickTime::Version version);
EffectCodec *createHslBalanceEffect(QuickTime::Version version);
EffectCodec *createTintEffect(QuickTime::Version version);
EffectCodec *createZoomEffect(QuickTime::Version version);
EffectCodec *createGeneralConvolutionEffect(QuickTime::Version version);
EffectCodec *createBlurEffect(QuickTime::Version version);
EffectCodec *createSharpenEffect(QuickTime::Version version);
EffectCodec *createEdgeDetectionEffect(QuickTime::Version version);
EffectCodec *createEmbossEffect(QuickTime::Version version);
EffectCodec *createFilmNoiseEffect(QuickTime::Version version);
EffectCodec *createSmpteEffect(QuickTime::Version version);
EffectCodec *createLensFlareEffect(QuickTime::Version version);
EffectCodec *createTravelingMatteEffect(QuickTime::Version version);

/**
 * The codec of the vector pictures that the 'path' video tracks hold; it is not
 * an effect, it has no sources.
 */
ImageCodec *createCurveCodec(QuickTime::Version version);

/**
 * Whether a point of the picture of a curve stream is on one of its shapes.
 *
 * @param x  The column of the point, in pixels of the picture.
 * @param y  Its row.
 */
bool curveHitTest(QuickTime::Version version, const byte *data, uint32 size, int32 x, int32 y);

/**
 * The pixels of a picture of a curve stream that a hit test finds, one byte for each pixel, 255 for a pixel that is on a
 * shape.
 *
 * @param alpha  Receives the rows of the picture from the top; left empty when every pixel is on a shape.
 */
void curveHitPixels(QuickTime::Version version, int width, int height, const byte *data, uint32 size, Common::Array<byte> &alpha);

/**
 * The codec of the water ripple. It moves the pixels of its destination; it is not
 * an effect, it has no sources.
 */
ImageCodec *createRippleCodec(QuickTime::Version version);

/**
 * The codec of the flames. Its frames hold no picture, only the rates of the
 * fire, and it makes its own picture.
 */
ImageCodec *createFireCodec(QuickTime::Version version);

/**
 * Register the codecs of the effects that the release has.
 *
 * @param manager  The manager; it owns the codecs.
 * @return how many were registered
 */
uint registerEffectCodecs(QuickTime::ComponentManager &manager, QuickTime::Version version);

} // End of namespace QuickTimeModern

#endif
