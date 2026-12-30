#pragma once

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>

// OpenXR can throttle an application to a multiple of the physical refresh
// interval. Keep the frame budget separate from the headset property.
class FrameClock {
public:
	using Clock = std::chrono::steady_clock;

	void OnWait(Clock::time_point returned, int64_t periodNs)
	{
		if (periodNs <= 0) {
			deadline = 0;
			return;
		}
		period = periodNs;
		deadline = Seconds(returned) + periodNs * 1e-9;
	}

	float RefreshRate(float runtimeHz) const
	{
		if (std::isfinite(runtimeHz) && runtimeHz > 0)
			return runtimeHz;
		const auto ns = period.load();
		// Preserve the old estimate only before the first timing sample.
		return ns > 0 ? static_cast<float>(1e9 / ns) : 90.f;
	}

	float Remaining(Clock::time_point now) const
	{
		const auto seconds = deadline.load() - Seconds(now);
		return seconds > 0 ? static_cast<float>(seconds) : 0.f;
	}

private:
	static double Seconds(Clock::time_point time)
	{
		return std::chrono::duration<double>(time.time_since_epoch()).count();
	}
	std::atomic<int64_t> period{ 0 };
	std::atomic<double> deadline{ 0 };
};
