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

// Tests of the audio units that the QuickTime 5 software synthesizer plays through: the mixer, the
// reverb, the peak limiter and the conversion to 16 bit samples.
//
// The reference data are what the original units made for the same signals: raw 32 bit floats
// (<name>.in*.f32 for what went in, <name>.out.f32 for what came out) and 16 bit samples
// (<name>.out.pcm). QUICKTIME_SYNTH_AUDIO_REFS names the folder that holds them; without it the
// tests that need them pass at once.

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "common/endian.h"
#include "common/util.h"
#include "common/stream.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/atoms_files.h"
#include "video/quicktime/modern/audio_graph.h"
#include "video/quicktime/modern/audio_graph_renderer.h"
#include "video/quicktime/modern/soft_synth_stream.h"
#include "video/quicktime/modern/synth_scheduler.h"

namespace QuickTimeAudioGraphTest {

using namespace QuickTimeModern;

typedef Common::Array<float> Signal;

inline Common::String refsFolder() {
	return QuickTimeAtomsFiles::environmentValue("QUICKTIME_SYNTH_AUDIO_REFS");
}

inline bool readFile(const char *name, Common::Array<byte> &bytes) {
	return QuickTimeAtomsFiles::readWholeFile(refsFolder() + "/" + name, bytes);
}

inline bool readSignal(const char *name, Signal &signal) {
	Common::Array<byte> bytes;
	if (!readFile(name, bytes))
		return false;

	signal.resize(bytes.size() / 4);
	for (uint i = 0; i < signal.size(); i++) {
		const uint32 bits = READ_LE_UINT32(&bytes[i * 4]);
		memcpy(&signal[i], &bits, 4);
	}

	return true;
}

// Plays a signal that was read from a file, from its first frame
class SignalSource : public AudioSource {
public:
	SignalSource(const Signal *send, const Signal *dry) : _send(send), _dry(dry) {}

	int32 render(const AudioTimeStamp &stamp, uint32 bus, AudioBuffer *data) override {
		const Signal *signal = bus == AudioGraph::kReverbSendBus ? _send : _dry;
		const size_t first = (size_t)stamp.sampleTime * 2;
		_block.resize(data->frames * 2);

		for (uint i = 0; i < _block.size(); i++)
			_block[i] = signal && first + i < signal->size() ? (*signal)[first + i] : 0.0f;

		if (data->data)
			memcpy(data->data, _block.data(), data->frames * 8);
		else
			data->data = _block.data();

		return 0;
	}

private:
	const Signal *_send;
	const Signal *_dry;
	Signal _block;
};

// Gives the signal of the file at the input that the unit asks for
typedef SignalSource InputSource;

// The largest difference between two signals, and the 16 bit samples that differ by more than one
inline double maxDifference(const Signal &a, const Signal &b) {
	double largest = 0.0;
	for (uint i = 0; i < a.size() && i < b.size(); i++) {
		const double difference = fabs((double)a[i] - (double)b[i]);
		if (difference > largest)
			largest = difference;
	}

	return largest;
}

inline Signal renderUnit(AudioUnit *unit, uint32 frames) {
	Signal out;
	out.resize(frames * 2);
	for (uint32 block = 0; block * 256 < frames; block++) {
		const uint32 count = MIN<uint32>(frames - block * 256, 256);
		AudioTimeStamp stamp;
		stamp.sampleTime = (double)(block * 256);
		AudioBuffer buffer;
		buffer.channels = 2;
		buffer.frames = count;
		buffer.data = nullptr;

		if (unit->render(stamp, 0, &buffer) != 0 || !buffer.data)
			return Signal();

		memcpy(&out[block * 256 * 2], buffer.data, count * 8);
	}

	return out;
}

// Remembers what a queue plays on it, and where the graph was when it did
class RecordingTarget : public SynthEventTarget {
public:
	struct Call {
		bool note;
		int32 first;
		int32 second;
		float pitchOrValue;
		float velocity;
		int32 offset;
		uint64 framesRendered;
	};

	explicit RecordingTarget(const AudioGraph *graph) : _graph(graph) {}

	int32 startNote(int32 patch, int32 group, float pitch, float velocity, int32 offsetSampleFrame) override {
		Call call = {true, patch, group, pitch, velocity, offsetSampleFrame, _graph->framesRendered()};
		calls.push_back(call);
		return 0;
	}

	int32 setPartParameter(uint32 parameter, uint32 element, float value, int32 offsetSampleFrame) override {
		Call call = {false, (int32)parameter, (int32)element, value, 0.0f, offsetSampleFrame, _graph->framesRendered()};
		calls.push_back(call);
		return 0;
	}

	Common::Array<Call> calls;

private:
	const AudioGraph *_graph;
};

inline void renderBlocks(AudioGraph *graph, uint32 blocks) {
	int16 samples[512];
	for (uint32 i = 0; i < blocks; i++)
		graph->renderPcm16(samples, 256);
}

} // End of namespace QuickTimeAudioGraphTest

class QuickTimeAudioGraphTestSuite : public CxxTest::TestSuite {
public:
	typedef QuickTimeAudioGraphTest::Signal Signal;

	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_prime_table() {
		QuickTimeModern::PrimeTable primes;
		TS_ASSERT_EQUALS(primes.nearestPrime(0), 2);
		TS_ASSERT_EQUALS(primes.nearestPrime(2), 2);
		TS_ASSERT_EQUALS(primes.nearestPrime(3), 3);
		TS_ASSERT_EQUALS(primes.nearestPrime(10), 11);
		TS_ASSERT_EQUALS(primes.nearestPrime(12), 11);
		TS_ASSERT_EQUALS(primes.nearestPrime(100), 101);
		TS_ASSERT_EQUALS(primes.nearestPrime(1000000), 27449);
	}

	void test_mixer() {
		if (QuickTimeAudioGraphTest::refsFolder().empty())
			return;

		Signal in0, in5, in63, expected;
		TS_ASSERT(QuickTimeAudioGraphTest::readSignal("mixer.in0.f32", in0));
		TS_ASSERT(QuickTimeAudioGraphTest::readSignal("mixer.in5.f32", in5));
		TS_ASSERT(QuickTimeAudioGraphTest::readSignal("mixer.in63.f32", in63));
		TS_ASSERT(QuickTimeAudioGraphTest::readSignal("mixer.out.f32", expected));

		QuickTimeModern::AudioMixer mixer;
		QuickTimeAudioGraphTest::SignalSource a(nullptr, &in0), b(nullptr, &in5), c(nullptr, &in63);
		mixer.makeConnection(0, &a, 1);
		mixer.makeConnection(5, &b, 1);
		mixer.makeConnection(63, &c, 1);

		Signal out = QuickTimeAudioGraphTest::renderUnit(&mixer, expected.size() / 2);
		TS_ASSERT_EQUALS(out.size(), expected.size());
		TS_ASSERT_EQUALS(QuickTimeAudioGraphTest::maxDifference(out, expected), 0.0);
	}

	void checkUnit(const char *name, QuickTimeModern::AudioUnit *unit, double tolerance) {
		Signal in, expected;
		TS_ASSERT(QuickTimeAudioGraphTest::readSignal((Common::String(name) + ".in.f32").c_str(), in));
		TS_ASSERT(QuickTimeAudioGraphTest::readSignal((Common::String(name) + ".out.f32").c_str(), expected));

		QuickTimeAudioGraphTest::SignalSource source(nullptr, &in);
		unit->makeConnection(0, &source, 1);
		unit->initialize();

		Signal out = QuickTimeAudioGraphTest::renderUnit(unit, expected.size() / 2);
		TS_ASSERT_EQUALS(out.size(), expected.size());
		const double difference = QuickTimeAudioGraphTest::maxDifference(out, expected);
		TS_TRACE(Common::String::format("%s: largest difference %g", name, difference).c_str());
		TS_ASSERT_LESS_THAN_EQUALS(difference, tolerance);
	}

	void test_reverb_22050() {
		if (QuickTimeAudioGraphTest::refsFolder().empty())
			return;

		QuickTimeModern::AudioMatrixReverb reverb;
		reverb.setSampleRate(22050.0);
		checkUnit("reverb22", &reverb, 1e-6);
	}

	void test_reverb_44100() {
		if (QuickTimeAudioGraphTest::refsFolder().empty())
			return;

		QuickTimeModern::AudioMatrixReverb reverb;
		reverb.setSampleRate(44100.0);
		checkUnit("reverb44", &reverb, 1e-6);
	}

	void test_limiter() {
		if (QuickTimeAudioGraphTest::refsFolder().empty())
			return;

		QuickTimeModern::AudioPeakLimiter limiter;
		limiter.setSampleRate(22050.0);
		checkUnit("limiter22", &limiter, 1e-6);
	}

	void test_float_to_pcm16() {
		if (QuickTimeAudioGraphTest::refsFolder().empty())
			return;

		Signal in;
		Common::Array<byte> expected;
		TS_ASSERT(QuickTimeAudioGraphTest::readSignal("pcm.in.f32", in));
		TS_ASSERT(QuickTimeAudioGraphTest::readFile("pcm.out.pcm", expected));

		Common::Array<int16> out;
		out.resize(in.size());
		QuickTimeModern::AudioOutputUnit::convertFloatToPcm16(in.data(), out.data(), in.size() / 2);

		TS_ASSERT_EQUALS(expected.size(), out.size() * 2);
		uint different = 0;
		for (uint i = 0; i < out.size() && i * 2 + 1 < expected.size(); i++) {
			if (out[i] != (int16)READ_LE_UINT16(&expected[i * 2]))
				different++;
		}

		TS_ASSERT_EQUALS(different, 0u);
	}

	void test_graph_chain() {
		if (QuickTimeAudioGraphTest::refsFolder().empty())
			return;

		Signal send0, send1, dry0, dry1, expected;
		Common::Array<byte> expectedPcm;
		TS_ASSERT(QuickTimeAudioGraphTest::readSignal("chain.send0.f32", send0));
		TS_ASSERT(QuickTimeAudioGraphTest::readSignal("chain.send1.f32", send1));
		TS_ASSERT(QuickTimeAudioGraphTest::readSignal("chain.dry0.f32", dry0));
		TS_ASSERT(QuickTimeAudioGraphTest::readSignal("chain.dry1.f32", dry1));
		TS_ASSERT(QuickTimeAudioGraphTest::readSignal("chain.out.f32", expected));
		TS_ASSERT(QuickTimeAudioGraphTest::readFile("chain.out.pcm", expectedPcm));

		QuickTimeModern::AudioGraph graph(22050.0);
		QuickTimeAudioGraphTest::SignalSource device0(&send0, &dry0), device1(&send1, &dry1);
		TS_ASSERT_EQUALS(graph.addDevice(&device0), 0);
		TS_ASSERT_EQUALS(graph.addDevice(&device1), 0);
		TS_ASSERT(graph.isRunning());

		const uint32 frames = expected.size() / 2;
		Common::Array<int16> pcm;
		pcm.resize(frames * 2);
		Signal out;
		out.resize(frames * 2);

		// The calls ask for odd numbers of frames: the graph renders whole blocks of 256
		uint32 done = 0;
		const uint32 steps[5] = {100, 333, 1024, 77, 4096};
		for (uint step = 0; done < frames; step = (step + 1) % 5) {
			const uint32 count = MIN<uint32>(steps[step], frames - done);
			graph.renderPcm16(&pcm[done * 2], count);
			done += count;
		}

		// A second graph with the same devices, asked for one block at a time: the floats of
		// every block are the output of the limiter
		QuickTimeModern::AudioGraph second(22050.0);
		QuickTimeAudioGraphTest::SignalSource secondDevice0(&send0, &dry0), secondDevice1(&send1, &dry1);
		second.addDevice(&secondDevice0);
		second.addDevice(&secondDevice1);
		for (uint32 block = 0; block * 256 < frames; block++) {
			int16 samples[512];
			second.renderPcm16(samples, 256);
			const float *floats = second.lastFloatBlock();
			TS_ASSERT(floats != nullptr);
			for (uint i = 0; floats && i < 512 && (block * 256 * 2 + i) < expected.size(); i++)
				out[block * 512 + i] = floats[i];
		}

		TS_ASSERT_EQUALS(QuickTimeAudioGraphTest::maxDifference(out, expected), 0.0);

		uint32 different = 0;
		int32 largest = 0;
		for (uint i = 0; i < pcm.size() && i * 2 + 1 < expectedPcm.size(); i++) {
			const int32 reference = (int16)READ_LE_UINT16(&expectedPcm[i * 2]);
			const int32 error = abs((int32)pcm[i] - reference);
			if (error > largest)
				largest = error;
			if (error > 1)
				different++;
		}

		TS_TRACE(Common::String::format("chain: largest difference %d in 16 bit samples", largest).c_str());
		TS_ASSERT_EQUALS(different, 0u);
		TS_ASSERT_LESS_THAN_EQUALS(largest, 1);
	}

	// An event waits four times the latency, which is held to 60.5 ms here: queued after 1280
	// frames it falls 5336.1 frames later, in the block that starts at 6400, 216 frames into it
	void test_event_is_played_in_its_block() {
		QuickTimeModern::AudioGraph graph(22050.0);
		QuickTimeModern::SynthScheduler scheduler;
		scheduler.setGraph(&graph);

		QuickTimeAudioGraphTest::RecordingTarget target(&graph);
		QuickTimeModern::SynthEventQueue queue(&scheduler, &target);
		QuickTimeAudioGraphTest::SignalSource device(nullptr, nullptr);
		TS_ASSERT_EQUALS(graph.addDevice(&device), 0);

		QuickTimeAudioGraphTest::renderBlocks(&graph, 5);
		scheduler.setLatency(60500.0);
		queue.scheduleNote(7, 2, 60, 100);
		queue.scheduleParameter(3, 91, 0.5);
		TS_ASSERT_EQUALS(queue.waitingEvents(), 2u);

		QuickTimeAudioGraphTest::renderBlocks(&graph, 40);
		TS_ASSERT_EQUALS(queue.waitingEvents(), 0u);
		TS_ASSERT_EQUALS(target.calls.size(), 2u);
		if (target.calls.size() != 2)
			return;

		TS_ASSERT(target.calls[0].note);
		TS_ASSERT_EQUALS(target.calls[0].first, 7);
		TS_ASSERT_EQUALS(target.calls[0].second, 2);
		TS_ASSERT_EQUALS(target.calls[0].pitchOrValue, 60.0f);
		TS_ASSERT_EQUALS(target.calls[0].velocity, 100.0f);
		TS_ASSERT_EQUALS(target.calls[0].offset, 6616);
		TS_ASSERT_EQUALS(target.calls[0].framesRendered, 6400u);

		TS_ASSERT(!target.calls[1].note);
		TS_ASSERT_EQUALS(target.calls[1].first, 91);
		TS_ASSERT_EQUALS(target.calls[1].second, 3);
		TS_ASSERT_EQUALS(target.calls[1].pitchOrValue, 0.5f);
		TS_ASSERT_EQUALS(target.calls[1].offset, 6400);
	}

	void test_latency_grows_to_four_blocks() {
		QuickTimeModern::AudioGraph graph(22050.0);
		QuickTimeModern::SynthScheduler scheduler;
		scheduler.setGraph(&graph);
		QuickTimeAudioGraphTest::RecordingTarget target(&graph);
		QuickTimeModern::SynthEventQueue queue(&scheduler, &target);
		QuickTimeAudioGraphTest::SignalSource device(nullptr, nullptr);
		graph.addDevice(&device);

		TS_ASSERT_EQUALS(scheduler.latency(), 40000.0);
		queue.scheduleNote(1, 0, 60, 100);
		QuickTimeAudioGraphTest::renderBlocks(&graph, 1);
		TS_ASSERT_DELTA(scheduler.latency(), 256.0 * 4000000.0 / 22050.0, 1e-6);
		TS_ASSERT_DELTA(scheduler.hostTime(), 256.0 * 1000000.0 / 22050.0, 1e-6);
	}

	void test_events_are_dropped_when_the_graph_is_not_running() {
		QuickTimeModern::AudioGraph graph(22050.0);
		QuickTimeModern::SynthScheduler scheduler;
		scheduler.setGraph(&graph);
		QuickTimeAudioGraphTest::RecordingTarget target(&graph);
		QuickTimeModern::SynthEventQueue queue(&scheduler, &target);

		queue.scheduleNote(1, 0, 60, 100);
		TS_ASSERT_EQUALS(queue.waitingEvents(), 0u);

		QuickTimeAudioGraphTest::SignalSource device(nullptr, nullptr);
		graph.addDevice(&device);
		queue.scheduleNote(1, 0, 60, 100);
		TS_ASSERT_EQUALS(queue.waitingEvents(), 1u);

		graph.removeDevice(&device);
		TS_ASSERT(!graph.isRunning());
	}

	void test_queue_holds_512_events() {
		QuickTimeModern::AudioGraph graph(22050.0);
		QuickTimeModern::SynthScheduler scheduler;
		scheduler.setGraph(&graph);
		QuickTimeAudioGraphTest::RecordingTarget target(&graph);
		QuickTimeModern::SynthEventQueue queue(&scheduler, &target);
		QuickTimeAudioGraphTest::SignalSource device(nullptr, nullptr);
		graph.addDevice(&device);

		for (int i = 0; i < 600; i++)
			queue.scheduleNote(1, 0, 60, 100);

		TS_ASSERT_EQUALS(queue.waitingEvents(), 512u);
		queue.clear();
		TS_ASSERT_EQUALS(queue.waitingEvents(), 0u);

		queue.scheduleNote(1, 0, 60, 100);
		queue.setFlushAll(true);
		QuickTimeAudioGraphTest::renderBlocks(&graph, 1);
		TS_ASSERT_EQUALS(target.calls.size(), 1u);
		TS_ASSERT_EQUALS(target.calls[0].offset, 0);
	}

	void test_clock_restarts_with_the_last_queue() {
		QuickTimeModern::AudioGraph graph(22050.0);
		QuickTimeModern::SynthScheduler scheduler;
		scheduler.setGraph(&graph);
		QuickTimeAudioGraphTest::SignalSource device(nullptr, nullptr);
		graph.addDevice(&device);

		{
			QuickTimeAudioGraphTest::RecordingTarget target(&graph);
			QuickTimeModern::SynthEventQueue queue(&scheduler, &target);
			QuickTimeAudioGraphTest::renderBlocks(&graph, 3);
			TS_ASSERT_EQUALS(scheduler.framesRendered(), 768);
		}

		TS_ASSERT_EQUALS(scheduler.framesRendered(), 0);
		TS_ASSERT_EQUALS(scheduler.hostTime(), 0.0);
		TS_ASSERT_EQUALS(scheduler.latency(), 40000.0);
	}

	void test_devices_take_the_free_buses() {
		QuickTimeModern::AudioGraph graph(22050.0);
		QuickTimeAudioGraphTest::SignalSource a(nullptr, nullptr), b(nullptr, nullptr), c(nullptr, nullptr);
		TS_ASSERT_EQUALS(graph.addDevice(&a), 0);
		TS_ASSERT_EQUALS(graph.addDevice(&b), 0);
		TS_ASSERT_EQUALS(graph.addDevice(&c), 0);
		TS_ASSERT_EQUALS(graph.deviceCount(), 3u);

		QuickTimeAudioGraphTest::renderBlocks(&graph, 1);
		TS_ASSERT(graph.sendMixer()->hasInput(0));
		TS_ASSERT(graph.sendMixer()->hasInput(2));
		TS_ASSERT(!graph.sendMixer()->hasInput(3));
		TS_ASSERT(graph.mainMixer()->hasInput(0));
		TS_ASSERT(graph.mainMixer()->hasInput(3));

		TS_ASSERT_EQUALS(graph.removeDevice(&b), 0);
		QuickTimeAudioGraphTest::renderBlocks(&graph, 1);
		TS_ASSERT(!graph.sendMixer()->hasInput(1));
		TS_ASSERT_EQUALS(graph.addDevice(&b), 0);
		QuickTimeAudioGraphTest::renderBlocks(&graph, 1);
		TS_ASSERT(graph.sendMixer()->hasInput(1));
		TS_ASSERT_EQUALS(graph.removeDevice(&c), 0);
		TS_ASSERT_EQUALS(graph.removeDevice(&c), -50);
	}

	// The stream reads slices of the renderer; they are the blocks of the graph
	void test_stream_reads_the_graph() {
		Signal send, dry;
		if (QuickTimeAudioGraphTest::refsFolder().empty()) {
			send.resize(4096);
			dry.resize(4096);
			for (uint i = 0; i < dry.size(); i++)
				dry[i] = (float)((int)(i * 37 % 200) - 100) / 400.0f;
		} else {
			TS_ASSERT(QuickTimeAudioGraphTest::readSignal("chain.dry0.f32", dry));
			TS_ASSERT(QuickTimeAudioGraphTest::readSignal("chain.send0.f32", send));
		}

		QuickTimeModern::AudioGraph direct(22050.0), streamed(22050.0);
		QuickTimeAudioGraphTest::SignalSource first(&send, &dry), second(&send, &dry);
		direct.addDevice(&first);
		streamed.addDevice(&second);

		class Renderer : public QuickTimeModern::AudioGraphRenderer {
		public:
			explicit Renderer(QuickTimeModern::AudioGraph *graph) : AudioGraphRenderer(graph) {}
			void command(const QuickTimeModern::SynthCommand &command) override {}
		} renderer(&streamed);

		TS_ASSERT_EQUALS(renderer.sliceFrames(), 256u);
		QuickTimeModern::SoftSynthStream stream(&renderer);
		TS_ASSERT_EQUALS(stream.getRate(), 22050);

		const int frames = 1500;
		Common::Array<int16> a, b;
		a.resize(frames * 2);
		b.resize(frames * 2);
		TS_ASSERT_EQUALS(stream.readBuffer(a.data(), frames * 2), frames * 2);
		direct.renderPcm16(b.data(), frames);

		uint different = 0;
		for (uint i = 0; i < a.size(); i++) {
			if (a[i] != b[i])
				different++;
		}

		TS_ASSERT_EQUALS(different, 0u);
	}
};
