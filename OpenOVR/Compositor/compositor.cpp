#include "stdafx.h"

#include "../Misc/Config.h"
#include "compositor.h"

#include <algorithm>

Compositor::~Compositor()
{
	if (chain) {
		OOVR_FAILED_XR_SOFT_ABORT(xrDestroySwapchain(chain));
		chain = XR_NULL_HANDLE;
	}
}

void Compositor::Invoke(const vr::Texture_t* texture, const vr::VRTextureBounds_t* bounds, XrSwapchainSubImage& subImage, std::optional<XruEye> eye, vr::EVRSubmitFlags submitFlags)
{
	if (bounds && bounds->vMin == 0.0f && bounds->vMax == 1.0f && bounds->uMin == 0.0f && bounds->uMax == 1.0f)
		bounds = nullptr;
	bool flipped = bounds && bounds->vMin > bounds->vMax;
	const bool copyBounds = oovr_global_configuration.InvertUsingShaders() || (flipped && CanInvertInCopy()) ||
	    (eye && bounds && submitFlags == vr::Submit_Default && oovr_global_configuration.CropSideBySide() &&
	        CanCropSideBySide(*texture, *bounds));
	CopyToSwapchain(texture, copyBounds ? bounds : nullptr, eye, submitFlags);
	subImage.swapchain = GetSwapChain();
	subImage.imageArrayIndex = 0; // This is *not* the swapchain index
	XrExtent2Di src = GetSrcSize();
	CalculateViewport(copyBounds ? nullptr : bounds, src.width, src.height, true, subImage.imageRect);
}

bool Compositor::RuntimeOffersFormat(int64_t format)
{
	// Read per session: a game can restart it, and only swapchain creation (rare) asks.
	static XrSession listedFor = XR_NULL_HANDLE;
	static std::vector<int64_t> formats;
	XrSession session = xr_session.get();
	if (session != listedFor) {
		formats.clear();
		uint32_t count = 0;
		if (XR_SUCCEEDED(xrEnumerateSwapchainFormats(session, 0, &count, nullptr)) && count) {
			formats.resize(count);
			if (!XR_SUCCEEDED(xrEnumerateSwapchainFormats(session, count, &count, formats.data())))
				formats.clear();
			formats.resize(formats.empty() ? 0 : count);
		}
		listedFor = session;
	}
	if (formats.empty())
		return true;
	return std::find(formats.begin(), formats.end(), format) != formats.end();
}

bool Compositor::CalculateViewport(const vr::VRTextureBounds_t* ptrBounds, int32_t width, int32_t height, bool supportsInvert, XrRect2Di& viewport)
{
	bool submitVerticallyFlipped = false;

	if (ptrBounds) {
		vr::VRTextureBounds_t newBounds = *ptrBounds;
		if (!supportsInvert && newBounds.vMin > newBounds.vMax) {
			float newMax = newBounds.vMin;
			newBounds.vMin = newBounds.vMax;
			newBounds.vMax = newMax;
			submitVerticallyFlipped = true;
		} else {
			submitVerticallyFlipped = false;
		}

		viewport.offset.x = (int)(newBounds.uMin * (float)width);
		viewport.offset.y = (int)(newBounds.vMin * (float)height);
		viewport.extent.width = (int)((newBounds.uMax - newBounds.uMin) * (float)width);
		viewport.extent.height = (int)((newBounds.vMax - newBounds.vMin) * (float)height);
	} else {
		viewport.offset.x = viewport.offset.y = 0;
		viewport.extent.width = width;
		viewport.extent.height = height;
		submitVerticallyFlipped = false;
	}
	return submitVerticallyFlipped;
}
