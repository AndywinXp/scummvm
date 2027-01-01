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

#ifndef VIDEO_QUICKTIME_CODECS_INDEO3_COMPONENT_H
#define VIDEO_QUICKTIME_CODECS_INDEO3_COMPONENT_H

#include "common/array.h"
#include "graphics/surface.h"

#include "video/quicktime/codecs/codec_component.h"
#include "video/quicktime/codecs/indeo3_convert.h"

namespace QuickTime {

/**
 * What an Indeo module does to a frame: it fills the planes of the strips with 7 bit samples.
 *
 * The rest is the same for the two modules and is done by IndeoComponent: the negotiation, and the
 * conversion of the blocks that changed into the pixels of the output.
 */
class IndeoDecoder {
public:
	enum Result {
		kDecoded,  // The planes of the set that planeSet says hold the frame.
		kEmpty,    // The frame has no data: the picture stays as it is.
		kRefused,  // The header of the frame is not valid.
		kTrapped   // The data of the frame is not valid.
	};

	virtual ~IndeoDecoder() {}

	virtual const IndeoLayout &layout() const = 0;

	/** Makes the strips for an image whose size is a multiple of four. */
	virtual void setUp(uint width, uint height) = 0;

	virtual IndeoStrips &strips() = 0;

	/**
	 * Decodes a frame.
	 *
	 * @param planeSet  Gets the set of planes that the frame is in, 0 or 3.
	 */
	virtual Result decode(const byte *data, uint32 size, uint width, uint height, int &planeSet) = 0;
};

/**
 * The decompressor of an Indeo module.
 *
 * The two modules answer the negotiation by the same rules. The image has to be 16 to 640 samples
 * wide and 16 to 480 high, and a multiple of four in both directions to be written as a bitmap. The
 * module writes the bitmap of the display for the bitmap types of 8, 15 and 16 bits (and of 24 bits
 * in the releases that have it), at the size of the image or at twice the size; everything else is
 * raw output of three bytes per pixel, which the engine converts and scales.
 *
 * The pixels of the blocks that did not change are not written again, so the component keeps the
 * converted image of the frame before and gives the rows that a call asks for from it.
 */
class IndeoComponent : public DecompressorComponent {
public:
	~IndeoComponent() override;

	ComponentResult open(ComponentInstance *instance) override;
	void close(ComponentInstance *instance) override;

	ComponentResult getCodecInfo(CodecInfo &info) override;
	ComponentResult preDecompress(const DecompressRequest &request, CodecCapabilities &capabilities) override;
	ComponentResult decompressBand(const DecompressRequest &request) override;

protected:
	struct Module {
		const char *typeName;
		uint16 revisionLevel;
		uint32 decompressFlags;
		uint32 formatFlags;
		uint16 speed;
		bool acceptsBgr24;  // The bitmap of 24 bits, blue first, is one of the types it writes.
	};

	explicit IndeoComponent(const Module &module);

	virtual IndeoDecoder *createDecoder() const = 0;

private:
	struct State;

	State *stateFor(ComponentInstance *instance);
	State *currentState();
	bool initialize(State &state, const DecompressRequest &request);
	ComponentResult copyRows(State &state, const DecompressRequest &request);

	const Module _module;
	Common::Array<State *> _states;
	State *_defaultState;
};

} // End of namespace QuickTime

#endif
