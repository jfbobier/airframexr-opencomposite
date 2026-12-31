#pragma once

#include "generated/interfaces/vrtypes.h"
#ifdef WIN32
#ifdef SUPPORT_DX10
#include <atlbase.h>
#endif
#include <wrl/client.h>
#endif

#include "../Misc/xr_ext.h"
#include "../Misc/xrutil.h"

#include <memory>
#include <optional>
#include <vector>

#ifdef WIN32
using Microsoft::WRL::ComPtr;
#endif

typedef unsigned int GLuint;

class Compositor {
public:
	virtual ~Compositor();

	void Invoke(const vr::Texture_t* texture, const vr::VRTextureBounds_t* bounds, XrSwapchainSubImage& subImage, std::optional<XruEye> eye = std::nullopt, vr::EVRSubmitFlags submitFlags = vr::Submit_Default);
	bool CalculateViewport(const vr::VRTextureBounds_t* bounds, int32_t width, int32_t height, bool supportsInvert, XrRect2Di& viewport);

	virtual void InvokeCubemap(const vr::Texture_t* textures) = 0;
	virtual bool SupportsCubemap() { return false; }

	virtual XrSwapchain GetSwapChain() { return chain; };

	virtual XrExtent2Di GetSrcSize() { return { static_cast<int32_t>(createInfo.width), static_cast<int32_t>(createInfo.height) }; }
	/**
	 * Loads and unloads some context required for submitting textures to LibOVR. LoadSubmitContext is
	 *  called before calling either Invoke or ovr_CommitTextureSwapChain, and ResetSubmitContext after
	 *  calling both of them.
	 */
	virtual void LoadSubmitContext() {};
	virtual void ResetSubmitContext() {};

protected:
	// True if CopyToSwapchain can flip vertically-inverted bounds itself. A negative imageRect height is
	// invalid in OpenXR (XR_ERROR_SWAPCHAIN_RECT_INVALID), so such compositors always flip in the copy.
	virtual bool CanInvertInCopy() { return false; }

	// Can this backend copy just one half of a side-by-side texture into
	// an eye-sized image? Other layouts keep their original imageRect.
	virtual bool CanCropSideBySide(const vr::Texture_t&, const vr::VRTextureBounds_t&) { return false; }

	// True if the runtime lists this format in xrEnumerateSwapchainFormats (also true if the list can't be read,
	// so xrCreateSwapchain decides as before).
	static bool RuntimeOffersFormat(int64_t format);

	virtual void CopyToSwapchain(const vr::Texture_t* texture, const vr::VRTextureBounds_t* bounds, std::optional<XruEye> eye, vr::EVRSubmitFlags submitFlags) = 0;

	XrSwapchain chain = XR_NULL_HANDLE;

	// The request used to create the current swapchain. This can be used to check if the swapchain needs recreating.
	XrSwapchainCreateInfo createInfo{};

	// The format specified by the game when creating the swapchain. This is used for verifying the format hasn't changed, since
	// we do fiddle with it a bit to get the SRGB stuff done correctly.
	int64_t createInfoFormat;
};
