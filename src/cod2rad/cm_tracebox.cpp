/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include "q_shared.h"
#include "universal/assertive.h"
#include "model_headers/com_math.h"
#include "trace.h"

/*
=============
CM_CalcTraceExtents
=============
*/
void CM_CalcTraceExtents(TraceExtents *extents)
{
	for (int i = 0; i < 3; ++i)
	{
		float diff = extents->start[i] - extents->end[i];
		extents->invDelta[i] = diff != 0.0 ? 1.0 / diff : 0.0;
	}
}

/*
=============
CM_TraceBox
=============
*/
int CM_TraceBox(const TraceExtents *extents, const float mins[3], const float maxs[3], float fraction)
{
	float enterFrac = 0.0f, leaveFrac = fraction, sign = -1.0f;
	const float *bounds = mins;
	for (;;)
	{
		iassert(!IS_NAN((bounds)[0]) && !IS_NAN((bounds)[1]) && !IS_NAN((bounds)[2]));
		for (int t = 0; t < 3; ++t)
		{
			float dist1 = (extents->start[t] - bounds[t]) * sign;
			float dist2 = (extents->end[t] - bounds[t]) * sign;
			float frac;
			if (dist1 > 0.0f)
			{
				if (dist2 > 0.0f)
					return 1;
				frac = dist1 * extents->invDelta[t] * sign;
				if (frac >= leaveFrac)
					return 1;
				enterFrac = I_fmax(enterFrac, frac);
			}
			else if (dist2 > 0.0f)
			{
				frac = dist1 * extents->invDelta[t] * sign;
				if (enterFrac >= frac)
					return 1;
				leaveFrac = I_fmin(leaveFrac, frac);
			}
		}
		if (sign == 1.0f)
			break;
		sign = 1.0f;
		bounds = maxs;
	}
	return 0;
}

/*
=============
CM_TraceSphere
=============
*/
bool CM_TraceSphere(const TraceExtents *extents, const float origin[3], float radius, float fraction)
{
	vec3_t startOffset, delta, offset;

	Vec3Sub(origin, extents->start, startOffset);
	Vec3Sub(extents->end, extents->start, delta);
	float lengthSq = Vec3LengthSq(delta);
	lengthSq = I_fsel(-lengthSq, 1.0f, lengthSq);

	float sphereFraction = Vec3Dot(startOffset, delta) / lengthSq;
	sphereFraction = I_fclamp(sphereFraction, 0.0f, fraction);
	Vec3Mad(startOffset, -sphereFraction, delta, offset);
	return Vec3LengthSq(offset) >= radius * radius;
}
