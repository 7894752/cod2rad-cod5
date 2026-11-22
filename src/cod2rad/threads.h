/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef THREADS_H
#define THREADS_H
#include <windows.h>
enum
{
	THREAD_LOCK_COUNT = 1021
};
typedef void(*QuantumFunction)(int quantum, int threadIndex);
struct QuantumThreadGlobals
{
	int threadCount;
	volatile LONG locks[THREAD_LOCK_COUNT];
	QuantumFunction function;
	volatile LONG nextQuantum;
	int quantumCount;
	HANDLE threadHandles[4];
	DWORD threadIds[4];
};
extern QuantumThreadGlobals threadGlob;
extern "C"
{
	extern unsigned long progressStart;
	extern int progressCurrent, progressTotal, progressNextPrintAt, progressLastPercent;
}
void UpdateProgressPrint(void);
void PrintMsecDuration(int);
void UpdateProgress(int increment);
void SetProgress(int, int);
void BeginProgress(const char *);
void EndProgress(void);
unsigned int ThreadLockIndex(const void *);
void ReleaseThreadLock(const void *);
void AcquireThreadLock(const void *);
void ForEachQuantum(int, QuantumFunction, int);
#endif
