/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef RAD_OPTIONS_H
#define RAD_OPTIONS_H
struct options_t
{
	int threads;
	bool modelShadows;
	bool improveGridQuantization, saveRelight, relight;
	int supersampleAlphaCount, superSample, sunTraceRetries;
	float jitter;
	int traces, doubleTraces, traceFilter, basisDirCount, mask;
	float gridMaxColorError;
	float sunDirection[3], sunColor[3], sunUnscatteredColor[3], skyColor[3];
	float ambientColor[3];
	int sunPrimaryLightIndex;
	bool noPrimaryVis;
	int maxBounces;
	float radiosityScale, gamma, contrastGain;
	bool radiosityScaleSet, contrastGainSet, verbose, quiet;
	int warningLevel;
	char mapFilename[256], baseGame[68];
};
extern options_t options;

#endif
