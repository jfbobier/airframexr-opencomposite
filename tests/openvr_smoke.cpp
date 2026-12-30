#include "openvr-2.15.6.h"
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <windows.h>

// Windows smoke test for the stock OpenXR Simulator, using a public OpenVR loader.
// Use an isolated VR_OVERRIDE and XR_RUNTIME_JSON as described in tests/README.md.
int wmain(int argc, wchar_t** argv)
{
	if (argc != 3) {
		fprintf(stderr, "Usage: openvr_smoke.exe <absolute loader DLL> <actions.json>\n");
		return 1;
	}
	if (!std::filesystem::path(argv[1]).is_absolute())
		return 1;
	HMODULE loader = LoadLibraryW(argv[1]);
	if (!loader)
		return 2;
	auto init = reinterpret_cast<uint32_t(__cdecl*)(vr::EVRInitError*, vr::EVRApplicationType)>(GetProcAddress(loader, "VR_InitInternal"));
	auto get = reinterpret_cast<decltype(&vr::VR_GetGenericInterface)>(GetProcAddress(loader, "VR_GetGenericInterface"));
	auto close = reinterpret_cast<void(__cdecl*)()>(GetProcAddress(loader, "VR_ShutdownInternal"));
	if (!init || !get || !close)
		return 3;
	vr::EVRInitError error = vr::VRInitError_None;
	init(&error, vr::VRApplication_Scene);
	if (error) {
		printf("init failed %d\n", int(error));
		return 4;
	}
	auto system = static_cast<vr::IVRSystem*>(get(vr::IVRSystem_Version, &error));
	if (!system || error) {
		close();
		return 7;
	}
	auto compositor = static_cast<vr::IVRCompositor*>(get(vr::IVRCompositor_Version, &error));
	if (!compositor || error) {
		close();
		return 5;
	}
	auto input = static_cast<vr::IVRInput*>(get(vr::IVRInput_Version, &error));
	if (!input || error) {
		close();
		return 9;
	}
	const auto manifest = std::filesystem::absolute(argv[2]).string();
	if (!std::filesystem::is_regular_file(manifest)) {
		close();
		return 10;
	}
	auto manifestError = input->SetActionManifestPath(manifest.c_str());
	printf("manifest=%d\n", int(manifestError));
	fflush(stdout);
	if (manifestError) {
		close();
		return 11;
	}
	vr::VRActionHandle_t skeleton{}, rumble{};
	vr::VRActiveActionSet_t active{};
	vr::VRInputValueHandle_t hand{}, other{}, unknown{};
	input->GetActionSetHandle("/actions/main", &active.ulActionSet);
	input->GetActionHandle("/actions/main/in/left", &skeleton);
	input->GetActionHandle("/actions/main/out/rumble", &rumble);
	input->GetInputSourceHandle("/user/hand/left", &hand);
	input->GetInputSourceHandle("/user/hand/right", &other);
	input->GetInputSourceHandle("/user/hand/leftovers", &unknown);
	vr::TrackedDevicePose_t poses[vr::k_unMaxTrackedDeviceCount]{};
	{
		auto rc = compositor->WaitGetPoses(poses, vr::k_unMaxTrackedDeviceCount, nullptr, 0);
		printf("first wait rc=%d validHmd=%d\n", int(rc), int(poses[0].bPoseIsValid));
		fflush(stdout);
		if (rc != vr::VRCompositorError_None || !poses[0].bPoseIsValid) {
			close();
			return 6;
		}
	}
	uint32_t rid = 0, gid = 0;
	auto e1 = compositor->GetLastPosePredictionIDs(&rid, &gid);
	vr::TrackedDevicePose_t cached{};
	auto e2 = compositor->GetPosesForFrame(rid, &cached, 1);
	vr::Compositor_CumulativeStats stats{};
	compositor->GetCumulativeStats(&stats, sizeof(stats));
	float frequency = system->GetFloatTrackedDeviceProperty(0, vr::Prop_DisplayFrequency_Float);
	auto eventName = system->GetEventTypeNameFromEnum(vr::VREvent_TrackedDeviceActivated);
	printf("prediction=%u,%u result=%d,%d valid=%d pid=%u hz=%.2f remaining=%.6f event=%s smoothing=%d/%d\n",
	    rid, gid, int(e1), int(e2), cached.bPoseIsValid, stats.m_nPid, frequency, compositor->GetFrameTimeRemaining(),
	    eventName, compositor->IsMotionSmoothingSupported(), compositor->IsMotionSmoothingEnabled());
	fflush(stdout);
	bool good = rid && rid == gid && !e1 && !e2 && cached.bPoseIsValid && stats.m_nPid == GetCurrentProcessId()
	    && frequency > 0 && !strcmp(eventName, "VREvent_TrackedDeviceActivated");
	uint32_t count = 0;
	vr::BoneIndex_t parents[31]{};
	char name[64]{};
	auto sync = input->UpdateActionState(&active, sizeof(active), 1);
	auto e3 = input->GetBoneCount(skeleton, &count);
	auto e4 = input->GetBoneHierarchy(skeleton, parents, 31);
	auto e5 = input->GetBoneName(skeleton, 1, name, sizeof(name));
	auto e6 = input->GetBoneName(skeleton, 31, name, sizeof(name));
	auto e7 = input->GetBoneName(skeleton, 1, name, 2);
	printf("sync=%d bones=%u errors=%d/%d/%d root=%d aux=%d bone=%s invalid=%d short=%d\n", sync, count, e3, e4, e5, parents[0], parents[30], name, e6, e7);
	good &= !sync && !e3 && !e4 && !e5 && count == 31 && parents[0] == -1 && parents[30] == 0 && !strcmp(name, "wrist")
	    && e6 == vr::VRInputError_InvalidBoneIndex && e7 == vr::VRInputError_BufferTooSmall;
	fflush(stdout);
	auto h1 = input->TriggerHapticVibrationAction(rumble, 0, 0.01f, 0, 0.25f, hand);
	auto shortPulse = input->TriggerHapticVibrationAction(rumble, 0, 0, 100, 152.476f, hand);
	good &= !shortPulse;
	auto h2 = input->TriggerHapticVibrationAction(rumble, 0.001f, 0.002f, 152.5f, 0.5f, other);
	Sleep(5);
	auto sync2 = input->UpdateActionState(&active, sizeof(active), 1);
	auto h3 = input->TriggerHapticVibrationAction(rumble, 0, 0, 0, 0, hand);
	auto h4 = input->TriggerHapticVibrationAction(rumble, 0, 0, 0, 1, unknown);
	auto h5 = input->TriggerHapticVibrationAction(rumble, 0, -1, 0, 1, hand);
	auto h6 = input->TriggerHapticVibrationAction(skeleton, 0, 0, 0, 1, hand);
	printf("haptic immediate=%d delayed=%d stop=%d sync=%d invalidHand=%d negative=%d wrongtype=%d\n", h1, h2, h3, sync2, h4, h5, h6);
	good &= !h1 && !h2 && !h3 && !sync2 && h4 == vr::VRInputError_InvalidDevice && h5 == vr::VRInputError_InvalidParam && h6 == vr::VRInputError_WrongType;
	vr::InputBindingInfo_t bindings[4]{};
	uint32_t written = 0;
	auto b = input->GetActionBindingInfo(rumble, bindings, sizeof(bindings[0]), 4, &written);
	printf("binding result=%d count=%u device=%s path=%s\n", b, written, bindings[0].rchDevicePathName, bindings[0].rchInputPathName);
	good &= b == vr::VRInputError_None && written == 2 && strcmp(bindings[0].rchDevicePathName, bindings[1].rchDevicePathName)
	    && !strcmp(bindings[0].rchInputPathName, "/output/haptic") && !strcmp(bindings[1].rchInputPathName, "/output/haptic");
	constexpr uint32_t oldSize = offsetof(vr::InputBindingInfo_t, rchInputSourceType);
	struct LegacyBuffer {
		char first[oldSize];
		char second[oldSize];
		unsigned char guard[64];
	} old{};
	memset(old.guard, 0xf3, sizeof(old.guard));
	auto legacy = input->GetActionBindingInfo(rumble, reinterpret_cast<vr::InputBindingInfo_t*>(&old), oldSize, 2, &written);
	bool intact = true;
	for (auto value : old.guard)
		intact &= value == 0xf3;
	printf("legacy result=%d count=%u stride=%u guard=%d\n", legacy, written, oldSize, intact);
	good &= !legacy && written == 2 && intact && !memcmp(old.first, &bindings[0], oldSize) && !memcmp(old.second, &bindings[1], oldSize);
	vr::VRInputValueHandle_t origins[4]{};
	auto sk = input->GetActionOrigins(active.ulActionSet, skeleton, origins, 4);
	good &= !sk && origins[0] == hand && !origins[1];
	auto vib = input->GetActionOrigins(active.ulActionSet, rumble, origins, 4);
	printf("origins skeleton=%d rumble=%d distinct=%d\n", sk, vib, origins[0] != origins[1]);
	good &= !vib && origins[0] && origins[1] && origins[0] != origins[1] && !origins[2];
	auto overlay = static_cast<vr::IVROverlay*>(get(vr::IVROverlay_Version, &error));
	if (overlay && !error) {
		auto bad = overlay->TriggerLaserMouseHapticVibration(1, 0.01f, 100, 0.1f);
		vr::VROverlayHandle_t handle{};
		auto created = overlay->CreateOverlay("smoke.overlay", "Smoke", &handle);
		auto noTarget = overlay->TriggerLaserMouseHapticVibration(handle, 0.01f, 100, 0.1f);
		bool hover = overlay->IsHoverTargetOverlay(handle);
		printf("overlay bad=%d created=%d noTarget=%d hovered=%d\n", bad, created, noTarget, hover);
		good &= bad == vr::VROverlayError_InvalidHandle && !created && noTarget == vr::VROverlayError_InvalidTrackedDevice && !hover;
		if (!created)
			overlay->DestroyOverlay(handle);
	} else
		good = false;
	fflush(stdout);
	close();
	puts(good ? "OpenVR smoke test passed" : "OpenVR smoke test failed");
	return good ? 0 : 8;
}
