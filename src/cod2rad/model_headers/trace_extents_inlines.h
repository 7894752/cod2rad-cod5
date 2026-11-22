/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef TRACE_EXTENTS_INLINES_H
#define TRACE_EXTENTS_INLINES_H

/*
=============
ClearTraceExtents
=============
*/
inline void ClearTraceExtents(TraceWork *work)
{
	Vec4Clear(work->input.start);
	Vec4Clear(work->input.end);
	Vec4Clear(work->input.invDelta);
}

#endif
