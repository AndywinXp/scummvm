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

#ifndef VIDEO_QUICKTIME_MODERN_SOUND_QDM2_INTERNAL_H
#define VIDEO_QUICKTIME_MODERN_SOUND_QDM2_INTERNAL_H

#include "common/scummsys.h"

namespace QuickTimeModern {


typedef struct Qdm2BlockDesc {
	int32 size;
	void *data;
} Qdm2BlockDesc;

// The 'QDCA' atom of the sound description plus the answers of the decoder configuration.
typedef struct Qdm2StreamParams {
	int32 version;
	int32 channels;
	int32 sampleRate;
	int32 bitRate;
	int32 samplesPerFrame;
	int32 samplesPerBlock;
	int32 packetSize;
} Qdm2StreamParams;

typedef struct Qdm2DecoderOptions {
	int32 singleChannel;   // nonzero makes the decoder code one channel of a two channel stream
} Qdm2DecoderOptions;

typedef struct Qdm2Decoder Qdm2Decoder;


enum {
	kQdm2HuffmanTreeCount = 24,
	kQdm2HuffmanNodeCount = 256,
	kQdm2VlcNodeCount = 512,
	kQdm2SubPacketCapacity = 16,
	kQdm2FftToneCapacity = 1000, // ring buffer
	kQdm2FftCoefficientCapacity = 1000,
	kQdm2SoftClipEntries = 8117
};

// Least significant bit first.
typedef struct Qdm2BitReader {
	const uint8 *data; // the stream
	int32 bytePosition; // next byte to load
	uint32 bitBuffer;
	int32 bitCount;     // bits left in bitBuffer
	const uint8 *end;   // the first byte that is not read: what a damaged packet asks for past it is zero
} Qdm2BitReader;

// The original evaluates this expression inline, `bitCount + reader[3] - 8 * reader[1]`; it is not a
// function of the original.
static inline int32 qdm2BitsBitsLeft(const Qdm2BitReader *reader, int32 bitCount) {
	return bitCount + reader->bitCount - 8 * reader->bytePosition;
}

// value 0 is an escape code, a positive value is the decoded symbol + 1, a negative value is an inner
// node whose children are child[bit].
typedef struct Qdm2VlcNode {
	int16 value;
	uint8 child[2];
} Qdm2VlcNode;

// A doubly linked list sorted by weight.
typedef struct Qdm2HuffmanBuildNode {
	int32 weight;
	int32 next;
	int32 prev;
	int32 parent;
	int32 depth;
	int32 code;
} Qdm2HuffmanBuildNode;

typedef struct Qdm2SubPacket {
	int32 type;
	int32 size; // in bytes
	const uint8 *data;
} Qdm2SubPacket;

// A singly linked list of sub packets.
typedef struct Qdm2SubPacketNode {
	Qdm2SubPacket *packet;
	Qdm2SubPacketNode *next;
} Qdm2SubPacketNode;

// A decaying sinusoid that is added to the spectrum of the frame a few bins at a time, one step per call of
// qdm2FftGenerateTone; the tone lasts 2^(5 - toneClass) - 1 steps.
typedef struct Qdm2FftTone {
	float level;           // amplitude of the tone
	float *samplesIm;      // the bin of the tone in the imaginary spectrum of its channel
	float *samplesRe;      // the bin of the tone in the real spectrum of its channel
	const float *table;    // the five spreading coefficients of the sub bin (kQdm2ToneTable)
	int32 phase;           // phase in 1/512 turns
	int32 phaseShift;      // phase advance per step
	int32 toneClass;       // 0..3, the time resolution class of the tone
	int16 timeIndex;       // steps done
	int16 cutoff;          // 0..3, how many bins around the tone are spread (0..2) or only two (3)
} Qdm2FftTone;

typedef struct Qdm2FftCoefficient {
	int16 subPacket;
	uint8 channel;
	int16 offset;
	int16 exponent;
	uint8 phase;
} Qdm2FftCoefficient;

// Per channel 36 sub-band blocks of 32 samples, of which `blocks` are used.
typedef struct Qdm2SynthInput {
	int32 channels;
	int32 blocks;
	float samples[2][1152];
} Qdm2SynthInput;

// `sampleCount` = 32 * blocks samples per channel.
typedef struct Qdm2SynthOutput {
	int32 channels;
	int32 sampleCount;
	float samples[2][4608];
} Qdm2SynthOutput;

typedef struct Qdm2Synth {
	float synthBuffer[2][1024]; // the 512 sample ring of each channel, doubled
	int32 bufferOffset[2];      // ring write position of each channel
	int32 magic;                // 39302 while the record is allocated
} Qdm2Synth;

// Members that no recovered function reads are not listed.
typedef struct Qdm2HarmonicState {
	float sinTable[12][256];       // sin(i * j * 2 * pi / 256) for the multiples j = 1..12
	float cosTable[12][256];
	float previousAmplitudes[12];
	float amplitudes[12];
	float cosine16384[16384];      // cos(i * 2 * pi / 16384)
	int32 previousPhases[12];
	int32 phases[12];
	float previousLevel;
	float level;
	float phaseReferenceLevel;
	int32 phaseOffset;
	int32 mode;
	int32 wide;
	float scale;
} Qdm2HarmonicState;

typedef struct Qdm2HarmonicPartial {
	int32 level; // the first partial: its level index; the others: the signed fold of the level difference to the previous partial
	int32 phase; // the first block of a group of four: 3 bits; the other blocks: a variable length code, the phase difference to the previous block
} Qdm2HarmonicPartial;

// qdm2ReadHarmonicParameters builds four of these (26 words in the original).
typedef struct Qdm2HarmonicParameters {
	int32 level; // before the division by the scale of the state
	int32 phaseOffset; // 8 bits, the first block only
	int32 reserved[6]; // zero
	Qdm2HarmonicPartial partial[9]; // the partials 3..11
} Qdm2HarmonicParameters;

struct Qdm2Decoder {
	int32 fftOrderCopy;   // log2 of the FFT frame (11 + sub sampling)
	int32 groupOrder;     // log2 of the group size + 1 (7 + sub sampling)
	int32 fftSize;        // 1 << (10 + sub sampling)
	int32 fftSizeCopy;
	int32 groupSize;      // samples per group and channel, 1 << (6 + sub sampling)
	int32 fftFrameSize;   // 1 << (7 + sub sampling)
	int32 groupSizeCopy;
	int32 hasErrors;      // the packet is damaged (checksum or chunk type)
	int32 frameBytes;     // bytes of one packet
	uint32 noiseSeed;     // state of the pseudo random generator of the noise spectra
	Qdm2SubPacketNode allPackets[kQdm2SubPacketCapacity];  // the sub packets of the super block in stream order
	Qdm2SubPacket subPackets[kQdm2SubPacketCapacity];
	Qdm2SubPacketNode fftPackets[kQdm2SubPacketCapacity];  // the sub packets with an FFT part, sorted by type
	int32 fftPacketCount;
	Qdm2FftTone fftTones[kQdm2FftToneCapacity];            // ring buffer
	int32 fftToneReadIndex;
	int32 fftToneWriteIndex;
	Qdm2FftCoefficient fftCoefficients[kQdm2FftCoefficientCapacity];
	int32 fftCoefficientCount;
	int32 fftCoefficientFirst[5];
	int32 fftCoefficientLimit[5];
	const uint8 *inputEnd;                                 // the end of what is readable behind the packet, its padding included
	const uint8 *inputData;                                // the packet handed to qdm2DecodeBlock
	int32 inputSize;
	int32 subSampling;                                     // 0..2 from the sample rate
	int32 codedChannels;
	int32 outputChannels;
	int32 toneLimit;                                       // groupSize - 1
	int32 blockCounter;                                    // block of the super block, 0..15
	int32 fftLevelExp[6];
	struct {                                               // the work areas of the block decoding and of the synthesis
		struct { // the tone level decoding of a super block (the sub packets of types 8 and 10)
			float toneLevel[2][30][64];
			struct {
				uint8 levelBase[2][30][8];
				uint8 levelHi1[2][3][8][8];
				uint8 levelMid[2][26][8];
				uint8 levelHi2[2][26];
			} levels;
			uint8 codingMethod[2][30][64];  // written by the sub packet of type 11, read when the sub band samples are built
		} decode;
		// The spectrum of a frame and the input and output of the synthesis filter are one area: a damaged packet
		// makes the filter read what the spectrum left there, and the decoder does the same
		union {
			struct {
				float complexBuffer[514]; // the input of the FFT of qdm2CalculateFft
				float samplesIm[2 * 256]; // the imaginary spectrum of the frame, channel c at [c * 256 + bin] (the functions walk it as one array)
				float samplesRe[2 * 256]; // the real spectrum, same layout
			} fft;
			struct {
				Qdm2SynthInput input;
				Qdm2SynthOutput output;
			} synth;
		};
	} work;
	float pcmBuffer[1024];                                 // two blocks of output samples
	Qdm2HuffmanBuildNode *huffmanTrees[kQdm2HuffmanTreeCount];
	Qdm2VlcNode vlcTables[kQdm2HuffmanTreeCount][kQdm2VlcNodeCount];
	int32 fftMode;                                         // cleared by the configuration
	int32 fftSplit;                                        // cleared by the configuration
	Qdm2SubPacketNode harmonicPackets[kQdm2SubPacketCapacity];  
	Qdm2SubPacketNode synthesisPackets[kQdm2SubPacketCapacity]; 
	Qdm2Synth *synth;                                
	struct {
		float subbandSamples[2][30][128]; // 30 sub bands of 128 samples per channel, read by qdm2SynthesisFilter
		struct {
			uint8 toneLevels[2][30][64];                   // the tone level indices as bytes, written by qdm2FillToneLevelArray, read by the coding method
			uint8 maskedLevels[2][30][64];                 // the work array of qdm2FillCodingMethodArray
		} coding;
	} synthArea;
	uint8 quantizedCoefficients[2][10][8];                 // per channel 10 rows of 8 signed quantized tone level coefficients
	int32 rateClass;                                       // 0..2 from the bit rate
	int32 coefficientClass;                                // 0..4 from qdm2SelectCoeffPerSubband
	int32 noiseSampleIndex;
	int32 codingFlag;                                      // set by the sub packet types 2 and 3 of the header
	int32 hasNoise;                                        // the packet had a sub packet of type 8
	int32 hasToneLevels;                                   // tone levels were read from a super block
	int32 hasSynthesis;                                    // the packet had synthesis sub packets
	Qdm2HarmonicState harmonic;
	int32 harmonicPartialBits;                            // bits of a harmonic partial (14, 11 or 9)
	int32 harmonicMode;
	int32 harmonicPhaseEnabled;
	int32 harmonicWide;
	Qdm2HarmonicParameters harmonicParameters[4];          // the parameters of the four blocks of the group (qdm2ReadHarmonicParameters)
	float harmonicSamples[1024];                           // the output of the harmonic synthesis for the four blocks of the group, block b at [b * groupSize]
	uint8 bandLevels[2][8][19];                          // level of each band of the noise generator per channel and block of the group
	float noiseSpectra[64][514];
	int32 noiseSpectrumIndex;
	int32 bandLayout;                                      // band layout of the noise generator (index of kQdm2BandCount)
	int32 bandOrder;
	int32 bandBlocks;                                      // fftSize / 2^bandOrder
	int32 bandResolution;                                  // 1 << bandOrder
	int32 bandOrderCopy;
	float bandWindows[19][256];
	float *binAmplitude;                                   // groupSize floats
};

extern const int32 kQdm2HuffmanWeights[kQdm2HuffmanTreeCount][48];
extern const uint32 kQdm2BitMask[34];
extern const int32 kQdm2VlcBase[79];
extern const int32 kQdm2BandLayoutByRateIndex[7];
extern const int32 kQdm2BandLayoutBySelection[7];
extern const int32 kQdm2BandCount[6];
extern const int32 kQdm2BandEdges[5][21];
extern const float kQdm2NoiseScale[5];

int32 qdm2BitsGetBits(Qdm2BitReader *reader, int32 bitCount);
int32 qdm2BitsGetBit(Qdm2BitReader *reader);
int32 qdm2BitsSkipBit(Qdm2BitReader *reader);
int32 qdm2BitsGetBytePosition(const Qdm2BitReader *reader);
int32 qdm2GetVlc(const Qdm2VlcNode *table, int32 extended, Qdm2BitReader *reader);
int32 qdm2GetEscapedValue(Qdm2BitReader *reader);
int32 qdm2ReadChunkHeader(Qdm2BitReader *reader, Qdm2SubPacket *packet);

void qdm2HuffInsertSorted(Qdm2HuffmanBuildNode *nodes, int32 node, int32 count, int32 *head);
int32 qdm2HuffBuildTree(Qdm2HuffmanBuildNode *nodes, int32 count);
void qdm2TraverseHuffmanTree(Qdm2HuffmanBuildNode *nodes, int32 root, int32 *block, int32 *count);
void qdm2HuffBuildAndSerialize(Qdm2HuffmanBuildNode *nodes, int32 *block, int32 *count);
void qdm2HuffAppendBlockValue(int32 value, int32 *block, int32 *count);
int32 qdm2HuffReadBlockValue(const int32 *block, int32 *index);
int32 qdm2BuildHuffmanTables(Qdm2HuffmanBuildNode **trees, Qdm2VlcNode *decodeTables, const int32 *weights);
void qdm2FreeHuffmanTables(Qdm2HuffmanBuildNode **trees);
void qdm2BuildHuffmanDecodeTable(Qdm2VlcNode *table, const int32 *block, int32 *readIndex);

int32 qdm2SynthCreate(Qdm2Synth **synth);
int32 qdm2SynthReset(Qdm2Synth *synth);
int32 qdm2SynthDestroy(Qdm2Synth **synth);
int32 qdm2SynthFilter(Qdm2SynthOutput *output, const Qdm2SynthInput *input, Qdm2Synth *synth);
void qdm2SynthDct32(const float *input, float *output);
void qdm2SynthApplyWindow(const float *ring, float *output);
extern const float kQdm2SynthWindow[503];

int32 qdm2Create(Qdm2Decoder **decoder);
int32 qdm2Configure(Qdm2Decoder *decoder, Qdm2StreamParams *params, const Qdm2DecoderOptions *options);
void qdm2Destroy(Qdm2Decoder **decoder);
int32 qdm2SelectBitRateIndex(Qdm2Decoder *decoder, uint32 sampleRate, int32 bitRate, int32 channels);
int32 qdm2SelectCoeffPerSubband(int32 sampleRate, int32 channels, int32 bitRate, int32 *subSampling, int32 *coefficientClass);
float *qdm2DecodeBlock(Qdm2Decoder *decoder);
void qdm2BuildSoftClipTable(void);
void qdm2ConvertFloatsToPcm16(const float *samples, int16 *output, int32 count);
void qdm2InitSineTable(void);
void qdm2InitNoiseTable(void);
int32 qdm2InitNoiseSamplesAndRandomDequantTables(Qdm2Decoder *decoder);

// Filled in when a decoder is created; globals shared by all decoders.
extern float gQdm2SineTable[512];
extern float gQdm2NoiseSamples[4096];
extern float gQdm2NoiseTable[128];
extern float gQdm2FftEnvelope[5][31];
extern uint8 gQdm2ThirdsDigits[256][5];
extern uint8 gQdm2FifthsDigits[128][3];
extern const float kQdm2LevelGainA[64];
extern const float kQdm2LevelGainB[64];
extern const int32 kQdm2CoefficientRowOfSubband[3][30];
extern const int32 kQdm2LevelRowCount[3];
extern const int32 kQdm2LevelRowOfSubband[3][30];
extern const int32 kQdm2LevelRowWeight[3][10][30];
extern const int32 kQdm2LevelHigh1RowOfSubband[30];
extern const int32 kQdm2LevelHigh2IndexOfSubband[30];
extern const int32 kQdm2LevelMidSubband[26];
extern const int32 kQdm2LevelSplitThreshold[6];
extern const int32 kQdm2MaskingOffsets[30][4];
extern const int32 kQdm2DefaultCodingMethod[5][30];
extern const float kQdm2SubbandMagnitude[5];
extern const float kQdm2SubbandNoiseGain[30];
extern const float kQdm2SubbandLevels[7];
extern const float kQdm2SubbandLevels30[8];
extern const float kQdm2SubbandLevels34[9];
extern const int16 kQdm2LevelGroupOfTone[256];
extern const float kQdm2ToneTable[4][16][5];
extern const int32 kQdm2ToneOffsets[4][2];
extern const float kQdm2ToneSigns[4][2];
void qdm2InitState(Qdm2HarmonicState *state, int32 partialBits, int32 mode, int32 wide);
int32 qdm2InitHarmonicTables(Qdm2HarmonicState *state);
int32 qdm2BuildBandWindows(Qdm2Decoder *decoder);
void qdm2GenerateNoiseSpectra(Qdm2Decoder *decoder);
int32 qdm2AddBandEnvelope(Qdm2Decoder *decoder, float level, int32 first, int32 last, int32 band);
int32 qdm2SynthesizeNoise(Qdm2Decoder *decoder, int32 unused, const uint8 *levels, const uint8 *secondLevels, float *samplesIm, float *samplesRe);

void qdm2DecodeSuperBlock(Qdm2Decoder *decoder);
int32 qdm2SortChunksAndDecodeFftPackets(Qdm2Decoder *decoder);
Qdm2SubPacketNode *qdm2FindSubPacketByType(Qdm2Decoder *decoder, Qdm2SubPacketNode *list, int32 type);
int32 qdm2AverageToneLevelsAcrossChannels(Qdm2Decoder *decoder);
int32 qdm2ProcessToneLevelChunks(Qdm2Decoder *decoder, Qdm2SubPacketNode *list);
int32 qdm2ReadToneLevels(Qdm2Decoder *decoder, Qdm2SubPacketNode *list);
int32 qdm2ProcessSynthesisSubPackets(Qdm2Decoder *decoder, Qdm2SubPacketNode *list);
int32 qdm2ProcessSubPacket10(Qdm2Decoder *decoder, Qdm2SubPacketNode *node, int32 bitCount);
void qdm2ProcessSubPacket12(Qdm2Decoder *decoder, Qdm2SubPacketNode *node, int32 bitCount);
uint32 qdm2ReadFftLevelExponents(Qdm2Decoder *decoder, Qdm2SubPacketNode *list);
int32 qdm2DecodeFftPackets(Qdm2Decoder *decoder, Qdm2SubPacketNode *list);
int32 qdm2DecodeHarmonicPacket(Qdm2Decoder *decoder, Qdm2SubPacketNode *list);

int32 qdm2AverageQuantizedCoeffs(Qdm2Decoder *decoder);
int32 qdm2ProcessSubPacket9(Qdm2Decoder *decoder, Qdm2SubPacketNode *node);
void qdm2ProcessSubPacket11(Qdm2Decoder *decoder, Qdm2SubPacketNode *node, int32 bitCount);
void qdm2SynthfiltBuildSubbandSamples(Qdm2Decoder *decoder, Qdm2BitReader *reader, int32 bitCount, int32 firstGroup, int32 lastGroup);
int32 qdm2BuildSubbandSamplesFromNoise(Qdm2Decoder *decoder, int32 group);
int32 qdm2InitToneLevelDequantization(Qdm2Decoder *decoder, Qdm2BitReader *reader, int32 bitCount);
int32 qdm2FillToneLevelArray(Qdm2Decoder *decoder, int32 hasLevels);
int32 qdm2SynthesisFilter(Qdm2Decoder *decoder, int32 groupIndex);
int32 qdm2InitQuantizedCoeffsElem0(Qdm2Decoder *decoder, uint8 *coefficients, int32 count, Qdm2BitReader *reader, int32 bitCount);
int32 qdm2MixHarmonicTones(Qdm2Decoder *decoder, int32 channel, int32 groupIndex);
int32 qdm2FftAddNoiseSpectrum(Qdm2Decoder *decoder, int32 groupIndex, float *samplesIm, float *samplesRe);
int32 qdm2FftStartTone(Qdm2Decoder *decoder, int32 offset, int32 toneClass, int32 channel, int32 exponent, int32 phase);
int32 qdm2FftGenerateTone(Qdm2Decoder *decoder, Qdm2FftTone *tone);
int32 qdm2FftBuildFrameSpectrum(Qdm2Decoder *decoder, int32 groupIndex);
int32 qdm2FftAddToneCoefficient(Qdm2Decoder *decoder, int32 offset, int32 channel, int32 exponent, int32 phase, float *samplesIm, float *samplesRe);
void qdm2FftInitCoefficient(Qdm2Decoder *decoder, int32 subPacket, int32 offset, int32 index, int32 channel, int32 exponent, int32 phase);
int32 qdm2CalculateFft(Qdm2Decoder *decoder, int32 channel);
int32 qdm2FftToneSynthesizer(Qdm2Decoder *decoder, int32 groupIndex);
void qdm2DecodeFftPacketList(Qdm2Decoder *decoder, Qdm2SubPacketNode *list);
int32 qdm2FftDecodeTones(Qdm2Decoder *decoder, int32 level, Qdm2BitReader *reader, int32 secondTable);
int32 qdm2ReadHarmonicParameters(Qdm2Decoder *decoder, Qdm2SubPacketNode *list);
// Indexed [(channel * 30 + sub band) * 64 + entry] as the original does, because
// qdm2FixCodingMethodArray runs over the end of a row into the next one.
void qdm2FillCodingMethodArray(const uint8 *toneLevels, uint8 *maskedLevels, uint8 *codingMethod, int32 count, int32 channels,
	int32 bitBudget, int32 codingFlag, int32 coefficientClass);
void qdm2FixCodingMethodArray(int32 group, int32 channels, uint8 *codingMethod, int32 count);
int32 qdm2SynthesizeHarmonicFrame(Qdm2HarmonicState *state, float *output, const Qdm2HarmonicParameters *parameters, int8 subSampling,
	int32 first, int32 gain);
void qdm2RenderHarmonicPartials(Qdm2HarmonicState *state, float *output, int32 phase, int32 phaseAdvance, int32 sampleCount,
	float *previousAmplitudes, int32 *previousPhases, float *amplitudes, int32 *phases, float previousLevel, float level, int32 gain);
int32 qdm2ComputeHarmonicPhaseAdvance(Qdm2HarmonicState *state, float level);

// The transforms of the decoder, in sound_qdm2_fft.cpp
void qdm2RealFft(float *data, int32 order);
void qdm2CcsFft(float *data, int32 order);

} // End of namespace QuickTimeModern

#endif
