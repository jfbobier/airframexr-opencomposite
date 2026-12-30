#pragma once

#include <openxr/openxr.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <limits>
#include <mutex>
#include <vector>

namespace oovr::haptics {
struct Pulse {
	XrDuration duration;
	float frequency;
	float amplitude;
};

// Valve's driver guidance uses a single pulse for zero duration. A silent
// request stops the selected output. Let the XR runtime choose a frequency
// when a client (notably Unreal) supplies zero Hz.
inline bool Translate(double seconds, float hz, float amplitude, Pulse& out)
{
	const double ns = seconds * 1e9;
	if (!std::isfinite(ns) || ns < 0 || ns >= static_cast<double>((std::numeric_limits<XrDuration>::max)()) ||
	    !std::isfinite(hz) || hz < 0 || !std::isfinite(amplitude) || amplitude < 0)
		return false;

	out.duration = ns < 1 ? XR_MIN_HAPTIC_DURATION : static_cast<XrDuration>(ns);
	out.frequency = hz == 0 ? XR_FREQUENCY_UNSPECIFIED : hz;
	out.amplitude = (std::min)(amplitude, 1.0f);
	return true;
}

// Pump from action sync and frame submission. No sleeping, detached threads
// or callbacks into a previous OpenXR session.
class Queue {
public:
	using Clock = std::chrono::steady_clock;
	struct Event {
		Clock::time_point start;
		XrSession session;
		XrAction action;
		XrPath path;
		Pulse pulse;
	};

	bool Schedule(const Event& event)
	{
		std::lock_guard lock(mutex);
		if (events.size() >= 256)
			return false;
		const auto pos = std::upper_bound(events.begin(), events.end(), event.start,
		    [](auto when, const Event& item) { return when < item.start; });
		events.insert(pos, event);
		pending = true;
		return true;
	}

	template <typename Deliver>
	void Pump(Clock::time_point now, XrSession session, Deliver deliver)
	{
		if (!pending)
			return;
		std::lock_guard lock(mutex);
		auto it = events.begin();
		while (it != events.end() && it->start <= now) {
			if (it->session == session)
				deliver(*it);
			++it;
		}
		events.erase(events.begin(), it);
		pending = !events.empty();
	}

	bool Pending() const { return pending; }

	void Clear()
	{
		std::lock_guard lock(mutex);
		events.clear();
		pending = false;
	}

private:
	std::atomic<bool> pending{ false };
	std::mutex mutex;
	std::vector<Event> events;
};
} // namespace oovr::haptics
