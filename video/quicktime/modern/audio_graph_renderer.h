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

#ifndef VIDEO_QUICKTIME_MODERN_AUDIO_GRAPH_RENDERER_H
#define VIDEO_QUICKTIME_MODERN_AUDIO_GRAPH_RENDERER_H

#include "video/quicktime/modern/audio_graph.h"
#include "video/quicktime/modern/music_synth.h"

namespace QuickTimeModern {

/**
 * The synthesis of a renderer that plays through an audio graph: a slice is a block of the graph.
 * What a command does is left to the class that derives from it, which owns the devices.
 */
class AudioGraphRenderer : public SynthRenderer {
public:
	/** @param graph  The graph; it must outlive the renderer. */
	explicit AudioGraphRenderer(AudioGraph *graph) : _graph(graph) {}

	uint rate() const override { return (uint)_graph->sampleRate(); }
	uint sliceFrames() const override { return AudioGraph::kBlockFrames; }
	uint channelLimit() const override { return AudioMixer::kInputs - 1; }
	void render(int16 *out, uint frames) override { _graph->renderPcm16(out, frames); }

	AudioGraph *graph() const { return _graph; }

private:
	AudioGraph *_graph;
};

} // End of namespace QuickTimeModern

#endif
