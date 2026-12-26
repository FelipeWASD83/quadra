#pragma once

#include "Components/PrimitiveComponent.h"

namespace QuadraIndirectLight
{
	/**
	 * Small or flat things (trees, cars, lamps, fences, lot tiles) stay out of the ray traced scene (13.0): the light
	 * they bounce is not visible, and each instance costs time every frame. What is on screen still shades its
	 * surroundings by the screen traces, and the shadows do not change.
	 */
	inline void LeaveOut(UPrimitiveComponent* Component)
	{
		Component->SetVisibleInRayTracing(false);
		Component->SetAffectDynamicIndirectLighting(false);
	}
}
