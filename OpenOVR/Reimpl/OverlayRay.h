#pragma once

#include <openxr/openxr.h>
#include <cmath>

namespace oovr {
// Match the axis-aligned, front-facing quads submitted by BaseOverlay.
// The input direction need not be normalized.
inline bool IntersectFlatQuad(const XrCompositionLayerQuad& quad, const float* origin, const float* direction,
    float* point, float* uv, float& distance)
{
	if (!(direction[2] < 0 && quad.size.width > 0 && quad.size.height > 0))
		return false;
	const auto& center = quad.pose.position;
	const float t = (center.z - origin[2]) / direction[2];
	if (!(t >= 0))
		return false;
	const float x = origin[0] + t * direction[0];
	const float y = origin[1] + t * direction[1];
	const float u = (x - center.x) / quad.size.width + 0.5f;
	const float v = (y - center.y) / quad.size.height + 0.5f;
	const float length = t * std::hypot(direction[0], direction[1], direction[2]);
	if (!(u >= 0 && u <= 1 && v >= 0 && v <= 1) || !std::isfinite(length))
		return false;
	point[0] = x;
	point[1] = y;
	point[2] = center.z;
	uv[0] = u;
	uv[1] = v;
	distance = length;
	return true;
}
} // namespace oovr
