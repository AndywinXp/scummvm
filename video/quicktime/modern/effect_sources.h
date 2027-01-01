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

#ifndef VIDEO_QUICKTIME_MODERN_EFFECT_SOURCES_H
#define VIDEO_QUICKTIME_MODERN_EFFECT_SOURCES_H

#include "common/array.h"
#include "common/ptr.h"

#include "video/quicktime/modern/effects.h"
#include "video/quicktime/modern/media.h"

namespace QuickTimeModern {

/**
 * The sources of the track of an effect: the tracks that its 'ssrc' references
 * name, bound to the names that the sample of the effect uses by the input map
 * of its media. A source gives the picture of its track at the time of the
 * effect, decoded to the size of the effect.
 */
class EffectSources : public EffectContext {
public:
	explicit EffectSources(MediaHost &host);
	~EffectSources() override;

	/** Read the references and the input map of the track again. */
	void rebuild();

	/** Forget the pictures that were made. */
	void forget();

	void setTime(const EffectTime &time) { _time = time; }

	// EffectContext
	const EffectTime &frameTime() const override { return _time; }
	const Graphics::Surface *source(QuickTime::OSType name, int width, int height) override;
	const Graphics::Surface *sourceInFormat(QuickTime::OSType name, int width, int height, QuickTime::OSType format) override;
	bool sourceFields(QuickTime::OSType name, EffectFields &fields) override;

private:
	struct Source {
		QuickTime::OSType name;
		uint32 trackId;
		Common::SharedPtr<DecompressionSequence> sequence;
		const QuickTime::SampleDescription *description;
		int32 decoded;        // The frame in the picture, -1 for none.
		Layer *layer;
		int width;
		int height;
		QuickTime::OSType format;    // The pixel format of the picture.
		bool bigEndian;              // The words of a picture that is not converted were read as big endian ones.
		Common::Array<byte> bytes;   // The data of a frame that 3.0 shows as it is, as the pixels of a picture.
		Graphics::Surface view;      // The picture of those bytes.
		bool unconverted;

		Source() : name(0), trackId(0), description(nullptr), decoded(-1), layer(nullptr), width(0), height(0), format(0), bigEndian(false), unconverted(false) {}
	};

	MediaHost &_host;
	EffectTime _time;
	Common::Array<Source> _sources;

	void release(Source &source);
	QuickTime::ComponentResult decode(Source &source, FrameDataSource &frames, uint32 frame, int width, int height, QuickTime::OSType format,
		bool bigEndianWords);
	QuickTime::ComponentResult showAsPixels(Source &source, const Common::Array<byte> &data, const QuickTime::SampleDescription &description,
		int width, int height, QuickTime::OSType format, bool bigEndianWords);
};

} // End of namespace QuickTimeModern

#endif
