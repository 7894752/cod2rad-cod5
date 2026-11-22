/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include "cmdline.h"
#include "universal/assertive.h"
#include "cmdlib.h"
#include "bsp_local.h"
options_t options;

int GetProcessorCountClamped();
static void PrintBoolOption(const char *name, bool value);
static void PrintIntOption(const char *name, int value);
static void PrintFloatOption(const char *label, float value);
static void SetDefaultOptions();
static void SetExtraOptions();
void SetFastOptions();
static int PCL_Integer(int argc, char **const argv, int *destination, int min, int max);
static int PCL_Float(int argc, char **const argv, float *destination, float min, float max);
static int PCL_Verbose(int, char **const);
static int PCL_Quiet(int, char **const);
static int PCL_Warn(int argc, char **const argv);
static int PCL_TargetPlatform(int argc, char **const argv);
static int PCL_Fast(int, char **const);
static int PCL_Extra(int, char **const);
static int PCL_ModelShadow(int, char **const);
static int PCL_NoModelShadow(int, char **const);
static int PCL_RadiosityTraces(int argc, char **const argv);
static int PCL_RadiosityJitter(int argc, char **const argv);
static int PCL_SuperSampleAlpha(int argc, char **const argv);
static int PCL_SuperSample(int argc, char **const argv);
static int PCL_TraceFilterLinear(int, char **const);
static int PCL_TraceFilterPoint(int argc, char **const argv);
static int PCL_MaxBounces(int argc, char **const argv);
static int PCL_RadiosityScale(int argc, char **const argv);
static int PCL_Gamma(int argc, char **const argv);
static int PCL_ContrastGain(int argc, char **const argv);
static int PCL_NoRelight(int, char **const);
static int PCL_BasisDirCount(int argc, char **const argv);
static int PCL_Threads(int argc, char **const argv);
static int PCL_DumpOptions(int argc, char **const argv);
static int PCL_NoPrimaryVis(int, char **const);
static bool DispatchCommands_Internal(int argc, char **const argvStart, int minArgs);

/*
=============
GetProcessorCountClamped
=============
*/
int GetProcessorCountClamped()
{
	SYSTEM_INFO info;
	GetSystemInfo(&info);
	int count = (int)info.dwNumberOfProcessors;
	if (count < 1)
		count = 1;
	else if (count > 4)
		count = 4;
	return count;
}

/*
=============
SetFastOptions
=============
*/
void SetFastOptions()
{
	options.modelShadows = false;
	options.improveGridQuantization = false;
	options.superSample = 1;
	options.traces = 16;
	options.doubleTraces = 32;
	options.basisDirCount = 16;
}

/*
=============
SetExtraOptions
=============
*/
static void SetExtraOptions()
{
	options.modelShadows = true;
	options.improveGridQuantization = false;
	options.superSample = 4;
	options.sunTraceRetries = 16;
	options.traces = 48;
	options.doubleTraces = 96;
	options.basisDirCount = 64;
}

/*
=============
SetDefaultOptions
=============
*/
static void SetDefaultOptions()
{
	options.threads = GetProcessorCountClamped();
	options.modelShadows = true;
	options.improveGridQuantization = false;
	options.relight = true;
	options.saveRelight = true;
	options.supersampleAlphaCount = 4;
	options.superSample = 2;
	options.sunTraceRetries = 4;
	options.jitter = 0.75f;
	options.traces = 32;
	options.doubleTraces = 64;
	options.traceFilter = 1;
	options.basisDirCount = 32;
	options.sunDirection[0] = 0.441835f;
	options.sunDirection[1] = 0.568070f;
	options.sunDirection[2] = 0.694313f;
	options.sunColor[0] = 0.7f;
	options.sunColor[1] = 0.7f;
	options.sunColor[2] = 0.7f;
	options.sunUnscatteredColor[0] = 0.7f;
	options.sunUnscatteredColor[1] = 0.7f;
	options.sunUnscatteredColor[2] = 0.7f;
	options.skyColor[0] = 0.3f;
	options.skyColor[1] = 0.3f;
	options.skyColor[2] = 0.3f;
	options.maxBounces = 32;
	options.radiosityScale = 1;
	options.radiosityScaleSet = false;
	options.gamma = 2.2f;
	options.noPrimaryVis = false;
	options.mask = 65535;
	options.contrastGain = 0.3f;
	options.gridMaxColorError = 3.5f;
	options.verbose = false;
	options.quiet = false;
	options.warningLevel = 4;
	strcpy(options.baseGame, "main");
}

/*
=============
PCL_Integer
=============
*/
static int PCL_Integer(int argc, char **const argv, int *destination, int min, int max)
{
	iassert(argc >= 1);
	iassert(min < max);
	if (argc < 2)
		ErrorMsg("%s: missing argument\n", argv[0]);
	int value = atoi(argv[1]);
	*destination = value;
	if (value < min)
	{
		WarningMsg(1, "%s: clamping to %i\n", argv[0], min);
		*destination = min;
	}
	else if (value > max)
	{
		WarningMsg(1, "%s: clamping to %i\n", argv[0], max);
		*destination = max;
	}
	return 2;
}

/*
=============
PCL_Float
=============
*/
static int PCL_Float(int argc, char **const argv, float *destination, float min, float max)
{
	iassert(argc >= 1);
	iassert(min < max);
	if (argc < 2)
		ErrorMsg("%s: missing argument\n", argv[0]);
	float value = (float)atof(argv[1]);
	*destination = value;
	if (min > value)
	{
		WarningMsg(1, "%s: clamping to %g\n", argv[0], min);
		*destination = min;
	}
	else if (value > max)
	{
		WarningMsg(1, "%s: clamping to %g\n", argv[0], max);
		*destination = max;
	}
	return 2;
}

/*
=============
PCL_Verbose
=============
*/
static int PCL_Verbose(int, char **const)
{
	options.verbose = true;
	return 1;
}

/*
=============
PCL_Quiet
=============
*/
static int PCL_Quiet(int, char **const)
{
	options.quiet = true;
	return 1;
}

/*
=============
PCL_Warn
=============
*/
static int PCL_Warn(int argc, char **const argv)
{
	return PCL_Integer(argc, argv, &options.warningLevel, 0, 4);
}

/*
=============
PCL_TargetPlatform
=============
*/
static int PCL_TargetPlatform(int argc, char **const argv)
{
	PlatformSelect(argv[1]);
	return 2;
}

/*
=============
PCL_Fast
=============
*/
static int PCL_Fast(int, char **const)
{
	SetFastOptions();
	return 1;
}

/*
=============
PCL_Extra
=============
*/
static int PCL_Extra(int, char **const)
{
	SetExtraOptions();
	return 1;
}

/*
=============
PCL_ModelShadow
=============
*/
static int PCL_ModelShadow(int, char **const)
{
	options.modelShadows = true;
	return 1;
}

/*
=============
PCL_NoModelShadow
=============
*/
static int PCL_NoModelShadow(int, char **const)
{
	options.modelShadows = false;
	return 1;
}

/*
=============
PCL_RadiosityTraces
=============
*/
static int PCL_RadiosityTraces(int argc, char **const argv)
{
	int consumed = PCL_Integer(argc, argv, &options.traces, 16, 512);
	options.doubleTraces = 2 * options.traces;
	return consumed;
}

/*
=============
PCL_RadiosityJitter
=============
*/
static int PCL_RadiosityJitter(int argc, char **const argv)
{
	return PCL_Float(argc, argv, &options.jitter, 0.0f, 1.0f);
}

/*
=============
PCL_SuperSampleAlpha
=============
*/
static int PCL_SuperSampleAlpha(int argc, char **const argv)
{
	return PCL_Integer(argc, argv, &options.supersampleAlphaCount, 1, 31);
}

/*
=============
PCL_SuperSample
=============
*/
static int PCL_SuperSample(int argc, char **const argv)
{
	return PCL_Integer(argc, argv, &options.superSample, 1, 8);
}

/*
=============
PCL_TraceFilterLinear
=============
*/
static int PCL_TraceFilterLinear(int, char **const)
{
	options.traceFilter = 4;
	return 1;
}

/*
=============
PCL_TraceFilterPoint
=============
*/
static int PCL_TraceFilterPoint(int argc, char **const argv)
{
	options.traceFilter = 1;
	return 1;
}

/*
=============
PCL_MaxBounces
=============
*/
static int PCL_MaxBounces(int argc, char **const argv)
{
	return PCL_Integer(argc, argv, &options.maxBounces, 1, 256);
}

/*
=============
PCL_RadiosityScale
=============
*/
static int PCL_RadiosityScale(int argc, char **const argv)
{
	options.radiosityScaleSet = true;
	return PCL_Float(argc, argv, &options.radiosityScale, 0.0f, 10.0f);
}

/*
=============
PCL_Gamma
=============
*/
static int PCL_Gamma(int argc, char **const argv)
{
	return PCL_Float(argc, argv, &options.gamma, 0.25f, 4.0f);
}

/*
=============
PCL_ContrastGain
=============
*/
static int PCL_ContrastGain(int argc, char **const argv)
{
	options.contrastGainSet = true;
	return PCL_Float(argc, argv, &options.contrastGain, 0.0f, 1.0f);
}

/*
=============
PCL_NoRelight
=============
*/
static int PCL_NoRelight(int, char **const)
{
	options.relight = false;
	options.saveRelight = false;
	return 1;
}

/*
=============
PCL_BasisDirCount
=============
*/
static int PCL_BasisDirCount(int argc, char **const argv)
{
	return PCL_Integer(argc, argv, &options.basisDirCount, 16, 256);
}

/*
=============
PCL_Threads
=============
*/
static int PCL_Threads(int argc, char **const argv)
{
	return PCL_Integer(argc, argv, &options.threads, 1, 4);
}

/*
=============
PrintBoolOption
=============
*/
static void PrintBoolOption(const char *name, bool value)
{
	PrintMsg("%-30s %s\n", name, value ? "enabled" : "disabled");
}

/*
=============
PrintIntOption
=============
*/
static void PrintIntOption(const char *name, int value)
{
	PrintMsg("%-30s %i\n", name, value);
}

/*
=============
PrintFloatOption
=============
*/
static void PrintFloatOption(const char *label, float value)
{
	PrintMsg("%-30s %g\n", label, value);
}

/*
=============
PCL_DumpOptions
=============
*/
static int PCL_DumpOptions(int argc, char **const argv)
{
	PrintIntOption("number of threads:", options.threads);
	PrintFloatOption("radiosity scale:", options.radiosityScale);
	PrintFloatOption("contrast gain:", options.contrastGain);
	PrintFloatOption("gamma:", options.gamma);
	PrintIntOption("max bounces:", options.maxBounces);
	PrintIntOption("traces:", options.traces);
	PrintFloatOption("jitter:", options.jitter);
	PrintIntOption("alpha super sampling:", options.supersampleAlphaCount);
	PrintIntOption("lightmap super sampling:", options.superSample);
	PrintBoolOption("linear filter radiosity traces:", options.traceFilter == 4);
	PrintBoolOption("model shadows:", options.modelShadows);
	PrintIntOption("basis direction count:", options.basisDirCount);
	PrintBoolOption("verbose messages:", options.verbose);
	return 1;
}

/*
=============
PCL_NoPrimaryVis
=============
*/
static int PCL_NoPrimaryVis(int, char **const)
{
	options.noPrimaryVis = true;
	return 1;
}

const CmdlineOption cmdlineOptions[] = {
	{"-Verbose", "Turns on verbose prints", PCL_Verbose},
	{"-Quiet", "Turns off progress counters (can be used with -Verbose)", PCL_Quiet},
	{"-Warn", "Sets the warning level", PCL_Warn},
	{"-Platform", "Target platform (pc, etc)", PCL_TargetPlatform},
	{"-Fast", "Use fast presets for several options", PCL_Fast},
	{"-Extra", "Use high-quality presets for several options", PCL_Extra},
	{"-ModelShadow", "Allows model surfaces to cast shadows", PCL_ModelShadow},
	{"-NoModelShadow", "Prevents model surfaces from casting shadows", PCL_NoModelShadow},
	{"-Traces", "Number of traces to do from each sample point", PCL_RadiosityTraces},
	{"-Jitter", "Breaks up aliasing from trace pattern (0 none, 1 max)", PCL_RadiosityJitter},
	{"-SuperSampleAlpha", "Does N lookups to antialias each alpha mask test", PCL_SuperSampleAlpha},
	{"-SuperSample", "Turns each sample into NxN samples instead", PCL_SuperSample},
	{"-MaxBounces", "Stops radiosity after N bounces if it hasn't settled", PCL_MaxBounces},
	{"-RadiosityScale", "Scales intensity of all bounced light; 1 is no change", PCL_RadiosityScale},
	{"-TraceFilterLinear", "Linearly filter lightmap pixels hit by radiosity traces", PCL_TraceFilterLinear},
	{"-TraceFilterPoint", "Point sample lightmap pixels hit by  radiosity traces", PCL_TraceFilterPoint},
	{"-Gamma", "Gamma value assumed to be implicitly stored in textures", PCL_Gamma},
	{"-ContrastGain", "Increase lighting contrast (0 no change, 1 max)", PCL_ContrastGain},
	{"-NoRelight", "Disable optimization of using results from last compile", PCL_NoRelight},
	{"-BasisDirCount", "Sample directions used to approximate lightmap pixel", PCL_BasisDirCount},
	{"-Threads", "Allows using more or fewer threads than processors", PCL_Threads},
	{"-DumpOptions", "Displays current settings of most parameters", PCL_DumpOptions},
	{"-NoPrimaryVis", "Causes all lights to be treated as secondary for lightmaps", PCL_NoPrimaryVis}};

/*
=============
PCL_Usage
=============
*/
void PCL_Usage()
{
	PrintMsg("USAGE: cod2rad [args] mapname, where args is 0 or more of the following.\n");
	PrintMsg("Options ignore capitalization; it is only present in the list for clarity.\n");
	for (unsigned int i = 0; i < sizeof(cmdlineOptions) / sizeof(cmdlineOptions[0]); ++i)
		PrintMsg("%-20s %s\n", cmdlineOptions[i].option, cmdlineOptions[i].description);
}

/*
=============
DispatchCommands_Internal
=============
*/
static bool DispatchCommands_Internal(int argc, char **const argvStart, int minArgs)
{
	char **argv = argvStart;
	unsigned i = 0;
	while (argc > minArgs)
	{
		for (i = 0; i < sizeof(cmdlineOptions) / sizeof(cmdlineOptions[0]); ++i)
			if (!_stricmp(argv[0], cmdlineOptions[i].option))
			{
				int count = cmdlineOptions[i].handler(argc, argv);
				if (count <= 0)
				{
					PCL_Usage();
					return false;
				}
				argc -= count;
				argv += count;
				break;
			}
		if (i == sizeof(cmdlineOptions) / sizeof(cmdlineOptions[0]))
			break;
	}
	if (i != sizeof(cmdlineOptions) / sizeof(cmdlineOptions[0]))
	{
		if (argc == minArgs)
			return true;
		PCL_Usage();
		return false;
	}
	PCL_Usage();
	PrintMsg("\n");
	ErrorMsg("Unknown argument '%s'\n", argv[0]);
}

/*
=============
ParseCommandLine
=============
*/
bool ParseCommandLine(int argc, char *argv[])
{
	SetDefaultOptions();
	char executableDir[1024];
	strcpy(executableDir, argv[0]);
	char *slash = __max(strrchr(executableDir, '/'), strrchr(executableDir, '\\'));
	if (slash)
		*slash = 0;
	--argc;
	++argv;
	if (!argc)
	{
		PCL_Usage();
		return false;
	}
	SetFileExtensionRoot("d3d");
	strcpy(options.mapFilename, argv[argc - 1]);
	char *lastSlash = __max(strrchr(options.mapFilename, '/'), strrchr(options.mapFilename, '\\'));
	char *dot = strrchr(options.mapFilename, '.');
	if (dot && (!lastSlash || dot > lastSlash))
		*dot = 0;
	strcat(options.mapFilename, GetBspFileExtension());
	if (!DispatchCommands_Internal(argc, argv, 1))
		return false;
	if (!IsPlatformValid())
		return false;
	if (options.mapFilename[0] == '-' || options.mapFilename[0] == '?')
		return false;
	SetQdirFromPath(options.mapFilename);
	InitFileSystem(installDir, "", "");
	return true;
}
