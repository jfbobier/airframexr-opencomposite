// Build from the repository root with the bundled OpenXR headers:
// c++ -std=c++20 -pthread -Ilibs/openxr-sdk/include tests/compatibility.cpp -o compatibility-test
#include "../OpenOVR/Misc/FrameClock.h"
#include "../OpenOVR/Reimpl/Haptics.h"
#include "../OpenOVR/Reimpl/OverlayRay.h"

#include <cassert>
#include <limits>

using namespace std::chrono_literals;

static void TestTiming()
{
	FrameClock clock;
	const auto start = FrameClock::Clock::time_point{} + 1s;
	assert(clock.RefreshRate(0) == 90.f);
	assert(clock.Remaining(start) == 0);
	clock.OnWait(start, 10'000'000);
	assert(clock.RefreshRate(0) == 100.f);
	assert(std::abs(clock.Remaining(start + 4ms) - 0.006f) < 1e-6f);
	assert(clock.Remaining(start + 11ms) == 0);

	// A frame every two refreshes still means a 100 Hz display.
	clock.OnWait(start, 20'000'000);
	assert(clock.RefreshRate(100.f) == 100.f);
	assert(clock.RefreshRate(0) == 50.f);
	assert(clock.RefreshRate(std::numeric_limits<float>::quiet_NaN()) == 50.f);
	assert(std::abs(clock.Remaining(start + 4ms) - 0.016f) < 1e-6f);
	clock.OnWait(start, 0);
	assert(clock.Remaining(start) == 0);
	assert(clock.RefreshRate(120.f) == 120.f);
}

static void TestHaptics()
{
	using namespace oovr::haptics;
	Pulse pulse{};
	assert(Translate(3, 152.5f, 1.2f, pulse));
	assert(pulse.duration == 3'000'000'000LL && pulse.frequency == 152.5f && pulse.amplitude == 1);
	assert(Translate(0, 0, 0.5f, pulse));
	assert(pulse.duration == XR_MIN_HAPTIC_DURATION && pulse.frequency == XR_FREQUENCY_UNSPECIFIED);
	assert(Translate(0.002, 0, 0, pulse) && pulse.amplitude == 0);
	assert(!Translate(-1, 0, 1, pulse));
	assert(!Translate(1e10, 0, 1, pulse));
	assert(!Translate(1, -1, 1, pulse));
	assert(!Translate(1, 1, -1, pulse));
	assert(!Translate(1, std::numeric_limits<float>::infinity(), 1, pulse));
	assert(!Translate(1, 0, std::numeric_limits<float>::quiet_NaN(), pulse));

	Queue queue;
	const auto now = Queue::Clock::time_point{};
	const auto session = (XrSession)(uintptr_t)1;
	const auto action = (XrAction)(uintptr_t)2;
	const auto other = (XrSession)(uintptr_t)3;
	std::vector<XrPath> output;
	auto deliver = [&](const Queue::Event& event) { output.push_back(event.path); };
	assert(Translate(0.01, 50, 0.4f, pulse));
	assert(queue.Schedule({ now + 10ms, session, action, 42, pulse }));
	assert(queue.Schedule({ now + 5ms, session, action, 41, pulse }));
	assert(queue.Schedule({ now + 5ms, session, action, 43, pulse }));
	assert(queue.Schedule({ now + 5ms, other, action, 44, pulse }));
	queue.Pump(now + 4ms, session, deliver);
	assert(queue.Pending() && output.empty());
	queue.Pump(now + 5ms, session, deliver);
	assert((output == std::vector<XrPath>{ 41, 43 }));
	queue.Pump(now + 15ms, session, deliver);
	assert(!queue.Pending() && output.back() == 42 && output.size() == 3);
	for (int i = 0; i < 256; i++)
		assert(queue.Schedule({ now, session, action, 41, pulse }));
	assert(!queue.Schedule({ now, session, action, 42, pulse }));
	queue.Clear();
	queue.Pump(now, session, deliver);
	assert(!queue.Pending() && output.size() == 3);
}

static void TestOverlay()
{
	XrCompositionLayerQuad quad{};
	quad.size = { 2.f, 1.f };
	quad.pose.position = { 0, 0, -2 };
	float origin[3]{}, direction[]{ 0, 0, -2 };
	float point[3]{}, uv[2]{}, distance{};
	auto hit = [&] { return oovr::IntersectFlatQuad(quad, origin, direction, point, uv, distance); };
	assert(hit() && uv[0] == 0.5f && uv[1] == 0.5f && distance == 2 && point[2] == -2);
	direction[0] = 1;
	assert(hit() && uv[0] == 1);
	direction[0] = 2;
	assert(!hit());
	direction[0] = 0;
	direction[2] = 0;
	assert(!hit());
	direction[2] = 1;
	assert(!hit());
	direction[2] = -1;
	origin[1] = std::numeric_limits<float>::quiet_NaN();
	assert(!hit());
}

int main()
{
	TestTiming();
	TestHaptics();
	TestOverlay();
}
