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

#include "video/quicktime/modern/sound_qdm2_internal.h"

#include "common/util.h"

namespace QuickTimeModern {

int32 qdm2SynthReset(Qdm2Synth *synth) {
	int32 channel;

	for (channel = 0; channel < 2; ++channel) {
		synth->bufferOffset[channel] = 0;
		memset(synth->synthBuffer[channel], 0, sizeof(synth->synthBuffer[channel]));
	}

	return 0;
}

int32 qdm2SynthCreate(Qdm2Synth **synth) {
	Qdm2Synth *record;

	record = static_cast<Qdm2Synth *>(malloc(sizeof(Qdm2Synth)));
	*synth = record;
	if (!record)
		return -17;

	qdm2SynthReset(record);
	(*synth)->magic = 39302;

	return 0;
}

int32 qdm2SynthDestroy(Qdm2Synth **synth) {
	if ((*synth)->magic != 39302)
		return -18;

	(*synth)->magic = 0;
	free(*synth);
	*synth = NULL;

	return 0;
}

// Butterfly factors 0.5 / cos((2 i + 1) pi / 2^k); the original stores each stage's factors in the order
// its butterflies are computed, here they are in the order of i.
static const float kQdm2SynthDct32Stage1[16] = {
	0.500603020f, 0.505470932f, 0.515447319f, 0.531042576f, 0.553103924f, 0.582934976f, 0.622504115f, 0.674808323f,
	0.744536281f, 0.839349627f, 0.972568214f, 1.16943991f, 1.48416460f, 2.05778098f, 3.40760851f, 10.1900082f};
static const float kQdm2SynthDct32Stage2[8] = {0.502419293f, 0.522498608f, 0.566944063f, 0.646821797f, 0.788154602f, 1.06067765f,
	1.72244716f, 5.10114861f};
static const float kQdm2SynthDct32Stage3[4] = {0.509795606f, 0.601344883f, 0.899976194f, 2.56291556f};
static const float kQdm2SynthDct32Stage4[2] = {0.541196108f, 1.30656302f};
static const float kQdm2SynthDct32Stage5 = 0.707106769f;

// The original keeps its intermediate values in the registers of the floating point unit: a sum or difference is formed in double precision and rounded
// to float when stored, but the values kept on the
// floating point stack stay doubles (the sum chain of element 0, the differences of the pairs 1 and 2 of
// the last stage, the partial sums).
void qdm2SynthDct32(const float *input, float *output) {
	double stage1[32];
	double stage2[4][8];
	double stage3[8][4];
	double stage4[16][2];
	double sum[16];
	double difference[16];
	int32 block;
	int32 i;

	for (i = 0; i < 16; ++i) {
		double sample = (double)input[i] + (double)input[31 - i];

		stage1[i] = i == 0 ? sample : (double)(float)sample;
		stage1[16 + i] = (double)(float)(((double)input[i] - (double)input[31 - i]) * (double)kQdm2SynthDct32Stage1[i]);
	}

	for (block = 0; block < 2; ++block) {
		const double *source = &stage1[16 * block];

		for (i = 0; i < 8; ++i) {
			double added = source[i] + source[15 - i];
			double scaled = ((double)(float)source[i] - source[15 - i]) * (double)kQdm2SynthDct32Stage2[i];

			stage2[2 * block][i] = (block == 0 && i == 0) ? added : (double)(float)added;
			stage2[2 * block + 1][i] = (double)(float)scaled;
		}
	}

	for (block = 0; block < 4; ++block) {
		for (i = 0; i < 4; ++i) {
			double added = stage2[block][i] + stage2[block][7 - i];
			double scaled = ((double)(float)stage2[block][i] - stage2[block][7 - i]) * (double)kQdm2SynthDct32Stage3[i];

			stage3[2 * block][i] = (block == 0 && i == 0) ? added : (double)(float)added;
			stage3[2 * block + 1][i] = (double)(float)scaled;
		}
	}

	for (block = 0; block < 8; ++block) {
		for (i = 0; i < 2; ++i) {
			double added = stage3[block][i] + stage3[block][3 - i];
			double scaled = ((double)(float)stage3[block][i] - stage3[block][3 - i]) * (double)kQdm2SynthDct32Stage4[i];

			stage4[2 * block][i] = (block == 0 && i == 0) ? added : (double)(float)added;
			stage4[2 * block + 1][i] = (double)(float)scaled;
		}
	}

	for (block = 0; block < 16; ++block) {
		double added = stage4[block][0] + stage4[block][1];
		double scaled = ((double)(float)stage4[block][0] - stage4[block][1]) * (double)kQdm2SynthDct32Stage5;

		sum[block] = block == 0 ? added : (double)(float)added;
		difference[block] = (block == 1 || block == 2) ? scaled : (double)(float)scaled;
	}

	{
		float carry1 = (float)(difference[1] + sum[1]);
		double carry3 = difference[3] + sum[3];
		float carry5 = (float)(difference[5] + sum[5]);
		float carry7 = (float)(difference[7] + sum[7]);
		float carry9 = (float)(difference[9] + sum[9]);
		float carry11 = (float)(difference[11] + sum[11]);
		float carry13 = (float)(difference[13] + sum[13]);
		float carry15 = (float)(difference[15] + sum[15]);

		float negated27 = (float)(carry3 + sum[2]);
		float negated19 = (float)(carry3 + difference[2]);
		double chain6 = (double)carry7 + sum[6];
		float chain6Difference = (float)((double)carry7 + difference[6]);
		float chain7 = (float)(difference[7] + difference[6]);
		float chain10 = (float)((double)carry11 + sum[10]);
		float chain10Difference = (float)((double)carry11 + difference[10]);
		float chain11 = (float)(difference[11] + difference[10]);
		float chain14 = (float)((double)carry15 + sum[14]);
		float chain14Difference = (float)((double)carry15 + difference[14]);
		float chain15 = (float)(difference[15] + difference[14]);

		float negated29 = (float)(chain6 + sum[4]);
		float negated25 = (float)(chain6 + (double)carry5);
		float negated21 = (float)((double)chain6Difference + (double)carry5);
		float negated17 = (float)((double)chain6Difference + difference[4]);
		double output2 = (double)chain7 + difference[4];
		float output6 = (float)((double)chain7 + difference[5]);
		float output10 = (float)(difference[7] + difference[5]);

		double chain12 = (double)chain14 + sum[12];
		float chain12Sum = (float)((double)chain14 + (double)carry13);
		float chain12Difference = (float)((double)chain14Difference + (double)carry13);
		float chain13 = (float)((double)chain14Difference + difference[12]);
		float chain13Difference = (float)((double)chain15 + difference[12]);
		float chain13Next = (float)((double)chain15 + difference[13]);
		float output14Sum = (float)(difference[15] + difference[13]);

		float negated30 = (float)(chain12 + sum[8]);
		float negated28 = (float)(chain12 + (double)chain10);
		float negated26 = (float)((double)chain12Sum + (double)chain10);
		float negated24 = (float)((double)chain12Sum + (double)carry9);
		float negated22 = (float)((double)chain12Difference + (double)carry9);
		float negated20 = (float)((double)chain12Difference + (double)chain10Difference);
		float negated18 = (float)((double)chain13 + (double)chain10Difference);
		float negated16 = (float)((double)chain13 + difference[8]);
		double output1 = (double)chain13Difference + difference[8];
		float output3 = (float)((double)chain13Difference + (double)chain11);

		output[3] = output3;
		output[6] = output6;
		output[5] = (float)((double)chain13Next + (double)chain11);
		output[7] = (float)((double)chain13Next + difference[9]);
		output[10] = output10;
		output[9] = (float)((double)output14Sum + difference[9]);
		output[12] = (float)difference[3];
		output[14] = (float)difference[7];
		output[11] = (float)((double)output14Sum + difference[11]);
		output[0] = (float)difference[0];
		output[13] = (float)(difference[15] + difference[11]);
		output[1] = (float)output1;
		output[15] = (float)difference[15];
		output[2] = (float)output2;
		output[4] = (float)(difference[2] + difference[3]);
		output[8] = (float)difference[1];
		output[16] = -negated16;
		output[17] = -negated17;
		output[18] = -negated18;
		output[19] = -negated19;
		output[20] = -negated20;
		output[21] = -negated21;
		output[22] = -negated22;
		output[23] = -carry1;
		output[24] = -negated24;
		output[25] = -negated25;
		output[26] = -negated26;
		output[27] = -negated27;
		output[28] = -negated28;
		output[29] = -negated29;
		output[30] = -negated30;
		output[31] = -(float)sum[0];
	}
}

void qdm2SynthApplyWindow(const float *ring, float *output) {
	const float *window;
	int32 k;
	int32 tap;
	double sum;

	window = kQdm2SynthWindow;
	sum = (double)window[0] * ring[32];
	for (tap = 1; tap < 15; ++tap)
		sum += (double)window[tap] * ring[32 * (tap + 1)];

	output[0] = (float)sum;

	for (k = 1; k < 16; ++k) {
		const float *row = window + 15 + 16 * (k - 1);
		const int32 j = k - 1;

		sum = (double)row[0] * ring[1 + j];
		for (tap = 1; tap < 16; ++tap) {
			int32 index = (tap & 1) ? 48 + 64 * ((tap - 1) / 2) + j : 65 + 64 * ((tap - 2) / 2) + j;

			sum += (double)row[tap] * ring[index];
		}

		output[k] = (float)sum;
	}

	sum = (double)window[255] * ring[63];
	for (tap = 1; tap < 8; ++tap)
		sum += (double)window[255 + tap] * ring[63 + 64 * tap];

	output[16] = (float)sum;

	for (k = 17; k < 32; ++k) {
		const float *row = window + 263 + 16 * (k - 17);
		const int32 j = k - 17;

		sum = (double)row[0] * ring[15 - j];
		for (tap = 1; tap < 16; ++tap) {
			int32 index = (tap & 1) ? 62 + 64 * ((tap - 1) / 2) - j : 79 + 64 * ((tap - 2) / 2) - j;

			sum += (double)row[tap] * ring[index];
		}

		output[k] = (float)sum;
	}
}

int32 qdm2SynthFilter(Qdm2SynthOutput *output, const Qdm2SynthInput *input, Qdm2Synth *synth) {
	int32 channel;
	int32 block;
	float *ring;

	output->channels = input->channels;
	output->sampleCount = 32 * input->blocks;

	for (channel = 0; channel < input->channels; ++channel) {
		for (block = 0; block < input->blocks; ++block) {
			synth->bufferOffset[channel] -= 32;
			if (synth->bufferOffset[channel] < 0)
				synth->bufferOffset[channel] = 480;

			ring = synth->synthBuffer[channel] + synth->bufferOffset[channel];
			qdm2SynthDct32(&input->samples[channel][32 * block], ring);
			memcpy(ring + 512, ring, 32 * sizeof(float));
			qdm2SynthApplyWindow(ring, &output->samples[channel][32 * block]);
		}
	}

	return input->channels > 0 ? input->channels : 0;
}

// In the order qdm2SynthApplyWindow reads it: 15 coefficients for output sample 0, 15 rows of 16 for
// 1..15, 8 coefficients for 16, 15 rows of 16 for 17..31.
const float kQdm2SynthWindow[503] = {
	0.000442504999f, 0.00325012207f, 0.00700378418f, 0.0310821533f, 0.07862854f, 0.100311279f, 0.572036743f, 1.14498901f,
	-0.572036743f, 0.100311279f, -0.07862854f, 0.0310821533f, -0.00700378418f, 0.00325012207f, -0.000442504999f, -1.52590001e-05f,
	-0.000473021995f, 0.00332641602f, -0.00791931245f, 0.0305175781f, -0.0841827393f, 0.090927124f, -0.600219727f, 1.14428711f,
	0.543823242f, 0.108856201f, 0.073059082f, 0.0314788818f, 0.00611877395f, 0.00317382789f, 0.00039672901f, -1.52590001e-05f,
	-0.000534058025f, 0.00338745094f, -0.00886535645f, 0.0297851562f, -0.0897064209f, 0.0806884766f, -0.628295898f, 1.14221191f,
	0.515609741f, 0.116577148f, 0.0675201416f, 0.0317382812f, 0.0052947998f, 0.00308227492f, 0.000366210996f, -1.52590001e-05f,
	-0.000579833984f, 0.003433228f, -0.00984191895f, 0.0288848877f, -0.0951690674f, 0.0695953369f, -0.656219482f, 1.13876343f,
	0.487472534f, 0.123474121f, 0.06199646f, 0.0318450928f, 0.00448608398f, 0.00299072289f, 0.000320435007f, -1.52590001e-05f,
	-0.000625610002f, 0.00346374488f, -0.010848999f, 0.0278015137f, -0.100540161f, 0.0576171875f, -0.683914185f, 1.13392639f,
	0.459472656f, 0.129577637f, 0.0565338135f, 0.0318145752f, 0.003723145f, 0.00289916992f, 0.000289916992f, -1.52590001e-05f,
	-0.000686645973f, 0.00347900391f, -0.0118865967f, 0.0265350342f, -0.105819702f, 0.0447845459f, -0.71131897f, 1.12774658f,
	0.431655884f, 0.134887695f, 0.0511322021f, 0.0316619873f, 0.00300598098f, 0.00279235793f, 0.000259399007f, -1.52590001e-05f,
	-0.000747681013f, 0.00347900391f, -0.0129394531f, 0.0250854492f, -0.110946655f, 0.0310821533f, -0.738372803f, 1.120224f,
	0.404083252f, 0.139450073f, 0.0458374023f, 0.0313873291f, 0.00233459496f, 0.00268554711f, 0.000244141003f, -3.05180001e-05f,
	-0.000808715995f, 0.00346374488f, -0.0140228271f, 0.0234222412f, -0.115921021f, 0.0165100098f, -0.765029907f, 1.1113739f,
	0.376800537f, 0.143264771f, 0.0406341553f, 0.0310058594f, 0.00169372605f, 0.00257873489f, 0.000213623003f, -3.05180001e-05f,
	-0.000885009998f, 0.00341796898f, -0.01512146f, 0.0215759277f, -0.120697021f, 0.001068115f, -0.791213989f, 1.10121155f,
	0.349868774f, 0.146362305f, 0.0355529785f, 0.0305328369f, 0.00109863305f, 0.00245666504f, 0.000198363996f, -3.05180001e-05f,
	-0.000961304002f, 0.00337219192f, -0.0162353516f, 0.01953125f, -0.125259399f, -0.0152282706f, -0.816864014f, 1.08978271f,
	0.323318481f, 0.148773193f, 0.0306091309f, 0.0299377441f, 0.000549315999f, 0.00234985398f, 0.000167847f, -3.05180001e-05f,
	-0.00103759801f, 0.00328064011f, -0.0173492432f, 0.0172576904f, -0.129562378f, -0.0323791504f, -0.841949463f, 1.07711792f,
	0.297210693f, 0.150497437f, 0.0258178711f, 0.0292816162f, 3.05180001e-05f, 0.00224304199f, 0.000152588007f, -4.57759998e-05f,
	-0.00111389195f, 0.00317382789f, -0.0184631348f, 0.0148010254f, -0.133590698f, -0.0503540039f, -0.866363525f, 1.06321716f,
	0.271591187f, 0.151596069f, 0.0211791992f, 0.0285339355f, -0.000442504999f, 0.00212097191f, 0.000137329f, -4.57759998e-05f,
	-0.00120544399f, 0.00305175805f, -0.0195770264f, 0.0121154794f, -0.137298584f, -0.0691680908f, -0.890090942f, 1.04815674f,
	0.246505737f, 0.152069092f, 0.016708374f, 0.0277252197f, -0.000869750977f, 0.00201415992f, 0.00012207f, -6.10349998e-05f,
	-0.00129699695f, 0.0028839109f, -0.020690918f, 0.00923156738f, -0.140670776f, -0.0887756348f, -0.91305542f, 1.03193665f,
	0.221984863f, 0.15196228f, 0.0124206543f, 0.02684021f, -0.00126647903f, 0.00190734898f, 0.000106811996f, -6.10349998e-05f,
	-0.00138855004f, 0.0027008059f, -0.0217895508f, 0.0061340332f, -0.143676758f, -0.109161377f, -0.935195923f, 1.01461792f,
	0.198059082f, 0.151306152f, 0.00831604004f, 0.0259094238f, -0.00161743199f, 0.00178527797f, 0.000106811996f, -7.62940035e-05f,
	-0.001480103f, 0.00248718308f, -0.022857666f, 0.00282287598f, -0.146255493f, -0.130310059f, -0.956481934f, 0.996246338f,
	0.174789429f, 0.150115967f, 0.00439453078f, 0.0249328613f, -0.00193786598f, 0.00169372605f, 9.15530036e-05f, -0.00158691395f,
	-0.0239105225f, -0.148422241f, -0.976852417f, 0.152206421f, 0.000686645973f, -0.00222778297f, 7.62940035e-05f, 9.15530036e-05f,
	-0.00169372605f, -0.00193786598f, -0.0249328613f, 0.00439453078f, -0.150115967f, 0.174789429f, -0.996246338f, -0.956481934f,
	0.130310059f, -0.146255493f, -0.00282287598f, -0.022857666f, -0.00248718308f, -0.001480103f, 7.62940035e-05f, 0.000106811996f,
	-0.00178527797f, -0.00161743199f, -0.0259094238f, 0.00831604004f, -0.151306152f, 0.198059082f, -1.01461792f, -0.935195923f,
	0.109161377f, -0.143676758f, -0.0061340332f, -0.0217895508f, -0.0027008059f, -0.00138855004f, 6.10349998e-05f, 0.000106811996f,
	-0.00190734898f, -0.00126647903f, -0.02684021f, 0.0124206543f, -0.15196228f, 0.221984863f, -1.03193665f, -0.91305542f,
	0.0887756348f, -0.140670776f, -0.00923156738f, -0.020690918f, -0.0028839109f, -0.00129699695f, 6.10349998e-05f, 0.00012207f,
	-0.00201415992f, -0.000869750977f, -0.0277252197f, 0.016708374f, -0.152069092f, 0.246505737f, -1.04815674f, -0.890090942f,
	0.0691680908f, -0.137298584f, -0.0121154794f, -0.0195770264f, -0.00305175805f, -0.00120544399f, 4.57759998e-05f, 0.000137329f,
	-0.00212097191f, -0.000442504999f, -0.0285339355f, 0.0211791992f, -0.151596069f, 0.271591187f, -1.06321716f, -0.866363525f,
	0.0503540039f, -0.133590698f, -0.0148010254f, -0.0184631348f, -0.00317382789f, -0.00111389195f, 4.57759998e-05f, 0.000152588007f,
	-0.00224304199f, 3.05180001e-05f, -0.0292816162f, 0.0258178711f, -0.150497437f, 0.297210693f, -1.07711792f, -0.841949463f,
	0.0323791504f, -0.129562378f, -0.0172576904f, -0.0173492432f, -0.00328064011f, -0.00103759801f, 3.05180001e-05f, 0.000167847f,
	-0.00234985398f, 0.000549315999f, -0.0299377441f, 0.0306091309f, -0.148773193f, 0.323318481f, -1.08978271f, -0.816864014f,
	0.0152282706f, -0.125259399f, -0.01953125f, -0.0162353516f, -0.00337219192f, -0.000961304002f, 3.05180001e-05f, 0.000198363996f,
	-0.00245666504f, 0.00109863305f, -0.0305328369f, 0.0355529785f, -0.146362305f, 0.349868774f, -1.10121155f, -0.791213989f,
	-0.001068115f, -0.120697021f, -0.0215759277f, -0.01512146f, -0.00341796898f, -0.000885009998f, 3.05180001e-05f, 0.000213623003f,
	-0.00257873489f, 0.00169372605f, -0.0310058594f, 0.0406341553f, -0.143264771f, 0.376800537f, -1.1113739f, -0.765029907f,
	-0.0165100098f, -0.115921021f, -0.0234222412f, -0.0140228271f, -0.00346374488f, -0.000808715995f, 3.05180001e-05f, 0.000244141003f,
	-0.00268554711f, 0.00233459496f, -0.0313873291f, 0.0458374023f, -0.139450073f, 0.404083252f, -1.120224f, -0.738372803f,
	-0.0310821533f, -0.110946655f, -0.0250854492f, -0.0129394531f, -0.00347900391f, -0.000747681013f, 1.52590001e-05f, 0.000259399007f,
	-0.00279235793f, 0.00300598098f, -0.0316619873f, 0.0511322021f, -0.134887695f, 0.431655884f, -1.12774658f, -0.71131897f,
	-0.0447845459f, -0.105819702f, -0.0265350342f, -0.0118865967f, -0.00347900391f, -0.000686645973f, 1.52590001e-05f, 0.000289916992f,
	-0.00289916992f, 0.003723145f, -0.0318145752f, 0.0565338135f, -0.129577637f, 0.459472656f, -1.13392639f, -0.683914185f,
	-0.0576171875f, -0.100540161f, -0.0278015137f, -0.010848999f, -0.00346374488f, -0.000625610002f, 1.52590001e-05f, 0.000320435007f,
	-0.00299072289f, 0.00448608398f, -0.0318450928f, 0.06199646f, -0.123474121f, 0.487472534f, -1.13876343f, -0.656219482f,
	-0.0695953369f, -0.0951690674f, -0.0288848877f, -0.00984191895f, -0.003433228f, -0.000579833984f, 1.52590001e-05f, 0.000366210996f,
	-0.00308227492f, 0.0052947998f, -0.0317382812f, 0.0675201416f, -0.116577148f, 0.515609741f, -1.14221191f, -0.628295898f,
	-0.0806884766f, -0.0897064209f, -0.0297851562f, -0.00886535645f, -0.00338745094f, -0.000534058025f, 1.52590001e-05f, 0.00039672901f,
	-0.00317382789f, 0.00611877395f, -0.0314788818f, 0.073059082f, -0.108856201f, 0.543823242f, -1.14428711f, -0.600219727f,
	-0.090927124f, -0.0841827393f, -0.0305175781f, -0.00791931245f, -0.00332641602f, -0.000473021995f, 1.52590001e-05f};

} // End of namespace QuickTimeModern
