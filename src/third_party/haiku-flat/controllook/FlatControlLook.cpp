/*
 * Copyright 2021-2025 Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 *
 * Authors:
 *		Stephan Aßmus, superstippi@gmx.de
 *		John Scipione, jscipione@gmail.com
 *		Nahuel Tello, ntello@unarix.com.ar
 */


/*! FlatControlLook flat Haiku */


#include "FlatControlLook.h"

#include <algorithm>
#include <cmath>
#include <new>
#include <stdio.h>

#include <GradientLinear.h>
#include <Rect.h>
#include <Region.h>
#include <View.h>

#include "UIScale.h"


namespace BPrivate {

static const float kEdgeBevelLightTint = 1.0;
static const float kEdgeBevelShadowTint = 1.0;
static const float kHoverTintFactor = 0.55;
static const float kRadius = 3.0f;

static const float kButtonPopUpIndicatorWidth = 11;


// The look at the user interface scale, as Renku's own look draws it.


//!	A length of the look at 100%, a radius for example, at the scale.
static float
scaled(float value)
{
	const float scale = client_ui_scale();
	if (scale <= 1.0f)
		return value;
	return roundf(value * scale);
}


/*!	Draws the frame lines of _DrawFrame(), each \a width pixels wide, and
	insets \a rect by them. Each pixel at 100% becomes a block \a width
	pixels square, the corners included.
*/
static void
draw_frame(BView* view, BRect& rect, const rgb_color& left,
	const rgb_color& top, const rgb_color& right, const rgb_color& bottom,
	uint32 borders, int32 width)
{
	view->BeginLineArray(4 * width);

	if ((borders & BControlLook::B_LEFT_BORDER) != 0) {
		for (int32 i = 0; i < width; i++) {
			view->AddLine(BPoint(rect.left, rect.bottom),
				BPoint(rect.left, rect.top), left);
			rect.left++;
		}
	}
	if ((borders & BControlLook::B_TOP_BORDER) != 0) {
		for (int32 i = 0; i < width; i++) {
			view->AddLine(BPoint(rect.left, rect.top),
				BPoint(rect.right, rect.top), top);
			rect.top++;
		}
	}
	if ((borders & BControlLook::B_RIGHT_BORDER) != 0) {
		for (int32 i = 0; i < width; i++) {
			view->AddLine(BPoint(rect.right, rect.top),
				BPoint(rect.right, rect.bottom), right);
			rect.right--;
		}
	}
	if ((borders & BControlLook::B_BOTTOM_BORDER) != 0) {
		for (int32 i = 0; i < width; i++) {
			view->AddLine(BPoint(rect.left, rect.bottom),
				BPoint(rect.right, rect.bottom), bottom);
			rect.bottom--;
		}
	}

	view->EndLineArray();
}


/*!	As above, with the right top and left bottom corners in colors of their
	own, as _DrawFrame() with six colors draws them.
*/
static void
draw_frame(BView* view, BRect& rect, const rgb_color& left,
	const rgb_color& top, const rgb_color& right, const rgb_color& bottom,
	const rgb_color& rightTop, const rgb_color& leftBottom, uint32 borders,
	int32 width)
{
	view->BeginLineArray(6 * width);

	if ((borders & BControlLook::B_TOP_BORDER) != 0) {
		const float cornerLeft = rect.right - width + 1;
		for (int32 i = 0; i < width; i++) {
			if ((borders & BControlLook::B_RIGHT_BORDER) != 0) {
				view->AddLine(BPoint(rect.left, rect.top),
					BPoint(cornerLeft - 1, rect.top), top);
				view->AddLine(BPoint(cornerLeft, rect.top),
					BPoint(rect.right, rect.top), rightTop);
			} else {
				view->AddLine(BPoint(rect.left, rect.top),
					BPoint(rect.right, rect.top), top);
			}
			rect.top++;
		}
	}

	if ((borders & BControlLook::B_LEFT_BORDER) != 0) {
		const float cornerTop = rect.bottom - width + 1;
		for (int32 i = 0; i < width; i++) {
			view->AddLine(BPoint(rect.left, rect.top),
				BPoint(rect.left, cornerTop - 1), left);
			view->AddLine(BPoint(rect.left, cornerTop),
				BPoint(rect.left, rect.bottom), leftBottom);
			rect.left++;
		}
	}

	if ((borders & BControlLook::B_BOTTOM_BORDER) != 0) {
		for (int32 i = 0; i < width; i++) {
			view->AddLine(BPoint(rect.left, rect.bottom),
				BPoint(rect.right, rect.bottom), bottom);
			rect.bottom--;
		}
	}

	if ((borders & BControlLook::B_RIGHT_BORDER) != 0) {
		for (int32 i = 0; i < width; i++) {
			view->AddLine(BPoint(rect.right, rect.bottom),
				BPoint(rect.right, rect.top), right);
			rect.right--;
		}
	}

	view->EndLineArray();
}


// The rounded corners of frames and button backgrounds, with rings of a given
// width.


static void
draw_round_corner_frame_left_top(BView* view, BRect& cornerRect,
	const BRect& updateRect, const rgb_color& background,
	const rgb_color& edgeColor, const rgb_color& frameColor, int32 edgeWidth,
	int32 frameWidth)
{
	view->PushState();

	// constrain clipping region to corner
	view->ClipToRect(cornerRect);

	// background
	view->SetHighColor(background);
	view->FillRect(cornerRect);

	// outer edge
	BRect ellipseRect(cornerRect);
	ellipseRect.right = ellipseRect.left + ellipseRect.Width() * 2;
	ellipseRect.bottom = ellipseRect.top + ellipseRect.Height() * 2;

	view->SetHighColor(edgeColor);
	view->FillEllipse(ellipseRect);

	// frame
	ellipseRect.InsetBy(edgeWidth, edgeWidth);
	cornerRect.left += edgeWidth;
	cornerRect.top += edgeWidth;
	view->SetHighColor(frameColor);
	view->FillEllipse(ellipseRect);

	// prepare for bevel
	cornerRect.left += frameWidth;
	cornerRect.top += frameWidth;

	view->PopState();
}


static void
draw_round_corner_background_left_top(BView* view, BRect& cornerRect,
	const BRect& updateRect, const rgb_color& bevelColor,
	const BGradientLinear& fillGradient, int32 width)
{
	view->PushState();

	// constrain clipping region to corner
	view->ClipToRect(cornerRect);

	BRect ellipseRect(cornerRect);
	ellipseRect.right = ellipseRect.left + ellipseRect.Width() * 2;
	ellipseRect.bottom = ellipseRect.top + ellipseRect.Height() * 2;

	// bevel
	view->SetHighColor(bevelColor);
	view->FillEllipse(ellipseRect);

	// gradient
	ellipseRect.InsetBy(width, width);
	view->FillEllipse(ellipseRect, fillGradient);

	view->PopState();
}


static void
draw_round_corner_frame_right_top(BView* view, BRect& cornerRect,
	const BRect& updateRect, const rgb_color& background,
	const rgb_color& edgeTopColor, const rgb_color& edgeRightColor,
	const rgb_color& frameTopColor, const rgb_color& frameRightColor,
	int32 edgeWidth, int32 frameWidth)
{
	view->PushState();

	// constrain clipping region to corner
	view->ClipToRect(cornerRect);

	// background
	view->SetHighColor(background);
	view->FillRect(cornerRect);

	// outer edge
	BRect ellipseRect(cornerRect);
	ellipseRect.left = ellipseRect.right - ellipseRect.Width() * 2;
	ellipseRect.bottom = ellipseRect.top + ellipseRect.Height() * 2;

	BGradientLinear gradient;
	gradient.AddColor(edgeTopColor, 0);
	gradient.AddColor(edgeRightColor, 255);
	gradient.SetStart(cornerRect.LeftTop());
	gradient.SetEnd(cornerRect.RightBottom());
	view->FillEllipse(ellipseRect, gradient);

	// frame
	ellipseRect.InsetBy(edgeWidth, edgeWidth);
	cornerRect.right -= edgeWidth;
	cornerRect.top += edgeWidth;
	if (frameTopColor == frameRightColor) {
		view->SetHighColor(frameTopColor);
		view->FillEllipse(ellipseRect);
	} else {
		gradient.SetColor(0, frameTopColor);
		gradient.SetColor(1, frameRightColor);
		gradient.SetStart(cornerRect.LeftTop());
		gradient.SetEnd(cornerRect.RightBottom());
		view->FillEllipse(ellipseRect, gradient);
	}

	// prepare for bevel
	cornerRect.right -= frameWidth;
	cornerRect.top += frameWidth;

	view->PopState();
}


static void
draw_round_corner_background_right_top(BView* view, BRect& cornerRect,
	const BRect& updateRect, const rgb_color& bevelTopColor,
	const rgb_color& bevelRightColor, const BGradientLinear& fillGradient,
	int32 width)
{
	view->PushState();

	// constrain clipping region to corner
	view->ClipToRect(cornerRect);

	BRect ellipseRect(cornerRect);
	ellipseRect.left = ellipseRect.right - ellipseRect.Width() * 2;
	ellipseRect.bottom = ellipseRect.top + ellipseRect.Height() * 2;

	// bevel
	BGradientLinear gradient;
	gradient.AddColor(bevelTopColor, 0);
	gradient.AddColor(bevelRightColor, 255);
	gradient.SetStart(cornerRect.LeftTop());
	gradient.SetEnd(cornerRect.RightBottom());
	view->FillEllipse(ellipseRect, gradient);

	// gradient
	ellipseRect.InsetBy(width, width);
	view->FillEllipse(ellipseRect, fillGradient);

	view->PopState();
}


static void
draw_round_corner_frame_left_bottom(BView* view, BRect& cornerRect,
	const BRect& updateRect, const rgb_color& background,
	const rgb_color& edgeLeftColor, const rgb_color& edgeBottomColor,
	const rgb_color& frameLeftColor, const rgb_color& frameBottomColor,
	int32 edgeWidth, int32 frameWidth)
{
	view->PushState();

	// constrain clipping region to corner
	view->ClipToRect(cornerRect);

	// background
	view->SetHighColor(background);
	view->FillRect(cornerRect);

	// outer edge
	BRect ellipseRect(cornerRect);
	ellipseRect.right = ellipseRect.left + ellipseRect.Width() * 2;
	ellipseRect.top = ellipseRect.bottom - ellipseRect.Height() * 2;

	BGradientLinear gradient;
	gradient.AddColor(edgeLeftColor, 0);
	gradient.AddColor(edgeBottomColor, 255);
	gradient.SetStart(cornerRect.LeftTop());
	gradient.SetEnd(cornerRect.RightBottom());
	view->FillEllipse(ellipseRect, gradient);

	// frame
	ellipseRect.InsetBy(edgeWidth, edgeWidth);
	cornerRect.left += edgeWidth;
	cornerRect.bottom -= edgeWidth;
	if (frameLeftColor == frameBottomColor) {
		view->SetHighColor(frameLeftColor);
		view->FillEllipse(ellipseRect);
	} else {
		gradient.SetColor(0, frameLeftColor);
		gradient.SetColor(1, frameBottomColor);
		gradient.SetStart(cornerRect.LeftTop());
		gradient.SetEnd(cornerRect.RightBottom());
		view->FillEllipse(ellipseRect, gradient);
	}

	// prepare for bevel
	cornerRect.left += frameWidth;
	cornerRect.bottom -= frameWidth;

	view->PopState();
}


static void
draw_round_corner_background_left_bottom(BView* view, BRect& cornerRect,
	const BRect& updateRect, const rgb_color& bevelLeftColor,
	const rgb_color& bevelBottomColor, const BGradientLinear& fillGradient,
	int32 width)
{
	view->PushState();

	// constrain clipping region to corner
	view->ClipToRect(cornerRect);

	BRect ellipseRect(cornerRect);
	ellipseRect.right = ellipseRect.left + ellipseRect.Width() * 2;
	ellipseRect.top = ellipseRect.bottom - ellipseRect.Height() * 2;

	// bevel
	BGradientLinear gradient;
	gradient.AddColor(bevelLeftColor, 0);
	gradient.AddColor(bevelBottomColor, 255);
	gradient.SetStart(cornerRect.LeftTop());
	gradient.SetEnd(cornerRect.RightBottom());
	view->FillEllipse(ellipseRect, gradient);

	// gradient
	ellipseRect.InsetBy(width, width);
	view->FillEllipse(ellipseRect, fillGradient);

	view->PopState();
}


static void
draw_round_corner_frame_right_bottom(BView* view, BRect& cornerRect,
	const BRect& updateRect, const rgb_color& background,
	const rgb_color& edgeColor, const rgb_color& frameColor, int32 edgeWidth,
	int32 frameWidth)
{
	view->PushState();

	// constrain clipping region to corner
	view->ClipToRect(cornerRect);

	// background
	view->SetHighColor(background);
	view->FillRect(cornerRect);

	// outer edge
	BRect ellipseRect(cornerRect);
	ellipseRect.left = ellipseRect.right - ellipseRect.Width() * 2;
	ellipseRect.top = ellipseRect.bottom - ellipseRect.Height() * 2;

	view->SetHighColor(edgeColor);
	view->FillEllipse(ellipseRect);

	// frame
	ellipseRect.InsetBy(edgeWidth, edgeWidth);
	cornerRect.right -= edgeWidth;
	cornerRect.bottom -= edgeWidth;
	view->SetHighColor(frameColor);
	view->FillEllipse(ellipseRect);

	// prepare for bevel
	cornerRect.right -= frameWidth;
	cornerRect.bottom -= frameWidth;

	view->PopState();
}


static void
draw_round_corner_background_right_bottom(BView* view,
	BRect& cornerRect, const BRect& updateRect, const rgb_color& bevelColor,
	const BGradientLinear& fillGradient, int32 width)
{
	view->PushState();

	// constrain clipping region to corner
	view->ClipToRect(cornerRect);

	BRect ellipseRect(cornerRect);
	ellipseRect.left = ellipseRect.right - ellipseRect.Width() * 2;
	ellipseRect.top = ellipseRect.bottom - ellipseRect.Height() * 2;

	// bevel
	view->SetHighColor(bevelColor);
	view->FillEllipse(ellipseRect);

	// gradient
	ellipseRect.InsetBy(width, width);
	view->FillEllipse(ellipseRect, fillGradient);

	view->PopState();
}


static void
draw_round_bar_corner(BView* view, BRect& rect,
	const rgb_color& edgeLightColor, const rgb_color& edgeShadowColor,
	const rgb_color& frameLightColor, const rgb_color& frameShadowColor,
	const rgb_color& fillLightColor, const rgb_color& fillShadowColor,
	float leftInset, float topInset, float rightInset, float bottomInset,
	orientation orientation, int32 edgeWidth, int32 frameWidth)
{
	BGradientLinear gradient;
	gradient.AddColor(edgeShadowColor, 0);
	gradient.AddColor(edgeLightColor, 255);
	gradient.SetStart(rect.LeftTop());
	if (orientation == B_HORIZONTAL)
		gradient.SetEnd(rect.LeftBottom());
	else
		gradient.SetEnd(rect.RightTop());

	view->FillEllipse(rect, gradient);

	rect.left += leftInset * edgeWidth;
	rect.top += topInset * edgeWidth;
	rect.right += rightInset * edgeWidth;
	rect.bottom += bottomInset * edgeWidth;

	gradient.MakeEmpty();
	gradient.AddColor(frameShadowColor, 0);
	gradient.AddColor(frameLightColor, 255);
	gradient.SetStart(rect.LeftTop());
	if (orientation == B_HORIZONTAL)
		gradient.SetEnd(rect.LeftBottom());
	else
		gradient.SetEnd(rect.RightTop());

	view->FillEllipse(rect, gradient);

	rect.left += leftInset * frameWidth;
	rect.top += topInset * frameWidth;
	rect.right += rightInset * frameWidth;
	rect.bottom += bottomInset * frameWidth;

	gradient.MakeEmpty();
	gradient.AddColor(fillShadowColor, 0);
	gradient.AddColor(fillLightColor, 255);
	gradient.SetStart(rect.LeftTop());
	if (orientation == B_HORIZONTAL)
		gradient.SetEnd(rect.LeftBottom());
	else
		gradient.SetEnd(rect.RightTop());

	view->FillEllipse(rect, gradient);
}


FlatControlLook::FlatControlLook()
	: ForwardingControlLook()
{
}


FlatControlLook::~FlatControlLook()
{
}


// #pragma mark -


void
FlatControlLook::DrawButtonFrame(BView* view, BRect& rect, const BRect& updateRect,
	const rgb_color& base, const rgb_color& background, uint32 flags,
	uint32 borders)
{
	_DrawButtonFrame(view, rect, updateRect, kRadius, kRadius, kRadius, kRadius, base, background,
		1.0, 1.0, flags, borders);
}


void
FlatControlLook::DrawButtonFrame(BView* view, BRect& rect, const BRect& updateRect,
	float radius, const rgb_color& base, const rgb_color& background, uint32 flags,
	uint32 borders)
{
	_DrawButtonFrame(view, rect, updateRect, kRadius, kRadius, kRadius, kRadius, base, background,
		1.0, 1.0, flags, borders);
}


void
FlatControlLook::DrawButtonFrame(BView* view, BRect& rect,
	const BRect& updateRect, float leftTopRadius, float rightTopRadius,
	float leftBottomRadius, float rightBottomRadius, const rgb_color& base,
	const rgb_color& background, uint32 flags,
	uint32 borders)
{
	_DrawButtonFrame(view, rect, updateRect, kRadius, kRadius, kRadius, kRadius, base, background,
		1.0, 1.0, flags, borders);
}


void
FlatControlLook::DrawButtonBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders, orientation orientation)
{
	_DrawButtonBackground(view, rect, updateRect, kRadius, kRadius, kRadius, kRadius, base, false,
		flags, borders, orientation);
}


void
FlatControlLook::DrawButtonBackground(BView* view, BRect& rect,
	const BRect& updateRect, float radius, const rgb_color& base, uint32 flags,
	uint32 borders, orientation orientation)
{
	_DrawButtonBackground(view, rect, updateRect, kRadius, kRadius, kRadius, kRadius, base, false,
		flags, borders, orientation);
}


void
FlatControlLook::DrawButtonBackground(BView* view, BRect& rect,
	const BRect& updateRect, float leftTopRadius, float rightTopRadius,
	float leftBottomRadius, float rightBottomRadius, const rgb_color& base,
	uint32 flags, uint32 borders, orientation orientation)
{
	_DrawButtonBackground(view, rect, updateRect, kRadius, kRadius, kRadius, kRadius, base, false,
		flags, borders, orientation);
}


void
FlatControlLook::DrawMenuBarBackground(BView* view, BRect& rect, const BRect& updateRect,
	const rgb_color& base, uint32 flags, uint32 borders)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	// the surface edges

	// colors
	float topTint = 1.0;
	float bottomTint = 1.0;

	rgb_color customColor = base;
	bool isEnabled = (flags & B_DISABLED) != 0;
	bool isFocused = (flags & B_FOCUSED) != 0;

	if (isEnabled || isFocused) {
		customColor = tint_color(ui_color(B_WINDOW_TAB_COLOR), 1.0);
		rgb_color bevelColor1 = tint_color(customColor, 1.0);
		rgb_color bevelColor2 = tint_color(customColor, 1.0);

		topTint = 1.0;
		bottomTint = 1.0;

		draw_frame(view, rect,
			bevelColor1, bevelColor1,
			bevelColor2, bevelColor2,
			borders & B_TOP_BORDER, client_ui_unit());
	} else {
		rgb_color cornerColor = tint_color(customColor, 1.0);
		rgb_color bevelColorTop = tint_color(customColor, 1.0);
		rgb_color bevelColorLeft = tint_color(customColor, 1.0);
		rgb_color bevelColorRightBottom = tint_color(customColor, 1.0);

		topTint = 1.0;
		bottomTint = 1.0;

		draw_frame(view, rect,
			bevelColorLeft, bevelColorTop,
			bevelColorRightBottom, bevelColorRightBottom,
			cornerColor, cornerColor,
			borders, client_ui_unit());
	}

	// draw surface top
	_FillGradient(view, rect, customColor, topTint, bottomTint);
}


void
FlatControlLook::DrawMenuFieldFrame(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base,
	const rgb_color& background, uint32 flags, uint32 borders)
{
	_DrawButtonFrame(view, rect, updateRect, kRadius, kRadius, kRadius, kRadius, base, background,
		1.0, 1.0, flags, borders);
}


void
FlatControlLook::DrawMenuFieldFrame(BView* view, BRect& rect,
	const BRect& updateRect, float radius, const rgb_color& base,
	const rgb_color& background, uint32 flags, uint32 borders)
{
	_DrawButtonFrame(view, rect, updateRect, radius, radius, radius, radius, base, background, 1.0,
		1.0, flags, borders);
}


void
FlatControlLook::DrawMenuFieldFrame(BView* view, BRect& rect,
	const BRect& updateRect, float leftTopRadius,
	float rightTopRadius, float leftBottomRadius,
	float rightBottomRadius, const rgb_color& base,
	const rgb_color& background, uint32 flags, uint32 borders)
{
	_DrawButtonFrame(view, rect, updateRect, leftTopRadius, rightTopRadius, leftBottomRadius,
		rightBottomRadius, base, background, 1.0, 1.0, flags, borders);
}


void
FlatControlLook::DrawMenuFieldBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, bool popupIndicator,
	uint32 flags)
{
	_DrawMenuFieldBackgroundOutside(view, rect, updateRect, kRadius, kRadius, kRadius, kRadius,
		base, popupIndicator, flags);
}


void
FlatControlLook::DrawMenuFieldBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders)
{
	const float radius = scaled(kRadius);
	_DrawMenuFieldBackgroundInside(view, rect, updateRect, radius, radius,
		radius, radius, base, flags, borders);
}


void
FlatControlLook::DrawMenuFieldBackground(BView* view, BRect& rect,
	const BRect& updateRect, float radius, const rgb_color& base,
	bool popupIndicator, uint32 flags)
{
	_DrawMenuFieldBackgroundOutside(view, rect, updateRect, radius, radius,
		radius, radius, base, popupIndicator, flags);
}


void
FlatControlLook::DrawMenuFieldBackground(BView* view, BRect& rect,
	const BRect& updateRect, float leftTopRadius, float rightTopRadius,
	float leftBottomRadius, float rightBottomRadius, const rgb_color& base,
	bool popupIndicator, uint32 flags)
{
	_DrawMenuFieldBackgroundOutside(view, rect, updateRect, leftTopRadius,
		rightTopRadius, leftBottomRadius, rightBottomRadius, base,
		popupIndicator, flags);
}


void
FlatControlLook::DrawMenuBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	// surface top color
	rgb_color background = tint_color(base, 1.05);

	// inner bevel colors
	rgb_color bevelColor;

	bevelColor = tint_color(background, 1.1);

	// draw inner bevel, a pixel wide at 100%
	draw_frame(view, rect,
		bevelColor, bevelColor,
		bevelColor, bevelColor,
		borders, client_ui_unit());

	// draw surface top
	view->SetHighColor(background);
	view->FillRect(rect);
}


void
FlatControlLook::DrawMenuItemBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	// surface edges
	float topTint;
	float bottomTint;
	rgb_color selectedColor = base;

	if ((flags & B_ACTIVATED) != 0) {
		topTint = 0.9;
		bottomTint = 0.95;
	} else if ((flags & B_DISABLED) != 0) {
		topTint = 1.0;
		bottomTint = 1.0;
	} else {
		topTint = 0.9;
		bottomTint = 0.95;
	}

	rgb_color bevelShadowColor = (base.IsDark()) ? tint_color(selectedColor, 0.8) : tint_color(selectedColor, 1.2);

	// draw surface edges, a pixel wide at 100%
	draw_frame(view, rect,
		base, bevelShadowColor,
		base, bevelShadowColor,
		borders, client_ui_unit());

	// draw surface top
	view->SetLowColor(selectedColor);
	_FillGradient(view, rect, selectedColor, topTint, bottomTint);
}


void
FlatControlLook::DrawScrollBarBorder(BView* view, BRect rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();

	// set clipping constraints to rect
	view->ClipToRect(rect);

	bool isEnabled = (flags & B_DISABLED) == 0;
	bool isFocused = (flags & B_FOCUSED) != 0;

	view->SetHighColor(tint_color(base, 1.2));

	// stroke a line around the entire scrollbar, as wide as the border the
	// scroll bar leaves for it at the scale
	// take care of border highlighting, scroll target is focus view
	const int32 width = client_line_width(0);
	if (isEnabled && isFocused) {
		rgb_color borderColor = tint_color(base, 1.2);
		rgb_color highlightColor = tint_color(base, 1.2);

		view->BeginLineArray(4 * width);

		BRect outer = rect;
		for (int32 i = 0; i < width; i++) {
			view->AddLine(BPoint(outer.left + width, outer.bottom),
				BPoint(outer.right, outer.bottom), borderColor);
			view->AddLine(BPoint(outer.right, outer.top + width),
				BPoint(outer.right, outer.bottom - width), borderColor);

			if (orientation == B_HORIZONTAL) {
				view->AddLine(BPoint(outer.left, outer.top + width),
					BPoint(outer.left, outer.bottom), borderColor);
			} else {
				view->AddLine(BPoint(outer.left, outer.top),
					BPoint(outer.left, outer.bottom), highlightColor);
			}

			if (orientation == B_HORIZONTAL) {
				view->AddLine(BPoint(outer.left, outer.top),
					BPoint(outer.right, outer.top), highlightColor);
			} else {
				view->AddLine(BPoint(outer.left + width, outer.top),
					BPoint(outer.right, outer.top), borderColor);
			}
			outer.InsetBy(1, 1);
		}

		view->EndLineArray();
	} else {
		BRect outer = rect;
		for (int32 i = 0; i < width; i++) {
			view->StrokeRect(outer);
			outer.InsetBy(1, 1);
		}
	}

	view->PopState();
}


void
FlatControlLook::DrawScrollBarButton(BView* view, BRect rect,
	const BRect& updateRect, const rgb_color& base, const rgb_color& text,
	uint32 flags, int32 direction, orientation orientation, bool down)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	rgb_color arrowColor;

	bool isEnabled = (flags & B_DISABLED) == 0;

	if (isEnabled) {
		arrowColor = tint_color(text, 0.6);
		// if the base color is too dark, then lets make it lighter
		if (base.IsDark()) {
			arrowColor = tint_color(text, 1.3);
		}
	} else {
		arrowColor = tint_color(text, 0.4);
		// if the base color is too dark, then lets make it lighter
		if (base.IsDark()) {
			arrowColor = tint_color(text, 1.5);
		}
	}

	// clip to button
	view->PushState();
	view->ClipToRect(rect);

	flags &= ~B_FLAT;

	DrawScrollBarBackground(view, rect, updateRect, base, flags, orientation);
	const float unit = client_ui_unit();
	rect.InsetBy(unit, unit);
	DrawArrowShape(view, rect, updateRect, arrowColor, direction, flags, 1.0f);

	// revert clipping constraints
	view->PopState();
}


void
FlatControlLook::DrawScrollBarBackground(BView* view, BRect& rect1,
	BRect& rect2, const BRect& updateRect, const rgb_color& base, uint32 flags,
	orientation orientation)
{
	DrawScrollBarBackground(view, rect1, updateRect, base, flags, orientation);
	DrawScrollBarBackground(view, rect2, updateRect, base, flags, orientation);
}


void
FlatControlLook::DrawScrollBarBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();

	// set clipping constraints to rect
	view->ClipToRect(rect);

	bool isEnabled = (flags & B_DISABLED) == 0;

	// fill background, we'll draw arrows and thumb on top
	view->SetDrawingMode(B_OP_COPY);

	float gradient1Tint = 1.08;
	float gradient2Tint = 0.95;

	if (orientation == B_HORIZONTAL) {
		// dark vertical line on left edge
		// fill
		if (rect.Width() >= 0) {
			_FillGradient(view, rect, base, gradient1Tint, gradient2Tint,
				orientation);
		}
	} else {
		// dark vertical line on top edge
		// fill
		if (rect.Height() >= 0) {
			_FillGradient(view, rect, base, gradient1Tint, gradient2Tint,
				orientation);
		}
	}

	view->PopState();
}


void
FlatControlLook::DrawScrollBarThumb(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	orientation orientation, uint32 knobStyle)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();

	// set clipping constraints to rect
	view->ClipToRect(rect);

	// flags
	bool isEnabled = (flags & B_DISABLED) == 0;

	// colors
	rgb_color thumbColor = tint_color(ui_color(B_SCROLL_BAR_THUMB_COLOR), 1.09);
	rgb_color base_panel = ui_color(B_PANEL_BACKGROUND_COLOR);

	rgb_color light, dark, dark1, dark2;
	light = tint_color(base_panel, B_DARKEN_1_TINT);
	dark = tint_color(base_panel, B_DARKEN_1_TINT);
	dark1 = tint_color(base_panel, B_DARKEN_1_TINT);
	dark2 = tint_color(base_panel, B_DARKEN_1_TINT);

	// draw thumb over background
	view->SetDrawingMode(B_OP_OVER);
	view->SetHighColor(dark1);

	// the 100% drawing's pixels at the scale
	const float unit = client_ui_unit();

	// draw scroll thumb
	if (isEnabled) {
		// fill the clickable surface of the thumb
		// set clipping constraints to updateRect
		BRegion clipping(updateRect);
		DrawScrollBarBackground(view, rect, updateRect, base_panel, flags, orientation);
		if (orientation == B_HORIZONTAL)
			rect.InsetBy(0, 2 * unit);
		else
			rect.InsetBy(2 * unit, 0);
		view->SetHighColor(base_panel);
		view->FillRect(rect);

		const float radius = scaled(kRadius + 1);
		_DrawNonFlatButtonBackground(view, rect, updateRect, clipping, radius,
			radius, radius, radius, thumbColor, false, flags, B_ALL_BORDERS,
			orientation);
	} else {
		DrawScrollBarBackground(view, rect, updateRect, base_panel, flags, orientation);
	}

	knobStyle = B_KNOB_LINES; // Hard set of the knobstyle

	// draw knob style
	if (knobStyle != B_KNOB_NONE && isEnabled) {
		rgb_color knobLight = isEnabled
			? tint_color(thumbColor, 0.4)
			: tint_color(base_panel, 1.1);
		rgb_color knobDark = isEnabled
			? tint_color(thumbColor, 1.6)
			: tint_color(base_panel, 1.2);

		if (knobStyle == B_KNOB_DOTS) {
			// draw dots on the scroll bar thumb
			float hcenter = rect.left + rect.Width() / 2;
			float vmiddle = rect.top + rect.Height() / 2;
			BRect knob(hcenter, vmiddle, hcenter, vmiddle);

			if (orientation == B_HORIZONTAL) {
				view->SetHighColor(knobDark);
				view->FillRect(knob);
				view->SetHighColor(knobLight);
				view->FillRect(knob.OffsetByCopy(1, 1));

				float spacer = rect.Height();

				if (rect.left + 3 < hcenter - spacer) {
					view->SetHighColor(knobDark);
					view->FillRect(knob.OffsetByCopy(-spacer, 0));
					view->SetHighColor(knobLight);
					view->FillRect(knob.OffsetByCopy(-spacer + 1, 1));
				}

				if (rect.right - 3 > hcenter + spacer) {
					view->SetHighColor(knobDark);
					view->FillRect(knob.OffsetByCopy(spacer, 0));
					view->SetHighColor(knobLight);
					view->FillRect(knob.OffsetByCopy(spacer + 1, 1));
				}
			} else {
				// B_VERTICAL
				view->SetHighColor(knobDark);
				view->FillRect(knob);
				view->SetHighColor(knobLight);
				view->FillRect(knob.OffsetByCopy(1, 1));

				float spacer = rect.Width();

				if (rect.top + 3 < vmiddle - spacer) {
					view->SetHighColor(knobDark);
					view->FillRect(knob.OffsetByCopy(0, -spacer));
					view->SetHighColor(knobLight);
					view->FillRect(knob.OffsetByCopy(1, -spacer + 1));
				}

				if (rect.bottom - 3 > vmiddle + spacer) {
					view->SetHighColor(knobDark);
					view->FillRect(knob.OffsetByCopy(0, spacer));
					view->SetHighColor(knobLight);
					view->FillRect(knob.OffsetByCopy(1, spacer + 1));
				}
			}
		} else if (knobStyle == B_KNOB_LINES && isEnabled) {
			// draw lines on the scroll bar thumb
			// three dark and three light lines, each a pixel wide at 100%
			const int32 u = (int32)unit;
			static const int32 kDarkOffsets[] = { -3, 0, 3 };
			static const int32 kLightOffsets[] = { -2, 1, 4 };
			if (orientation == B_HORIZONTAL) {
				// where the middle line starts, as at 100% scaled
				float middle = u == 1 ? rect.Width() / 2
					: floorf((rect.Width() + 1 - u) / 2);

				view->BeginLineArray(6 * u);
				for (int32 i = 0; i < 3; i++) {
					for (int32 j = 0; j < u; j++) {
						const float dark = rect.left + middle
							+ kDarkOffsets[i] * u + j;
						const float light = rect.left + middle
							+ kLightOffsets[i] * u + j;
						view->AddLine(BPoint(dark, rect.top + 2 * u),
							BPoint(dark, rect.bottom - 2 * u), knobDark);
						view->AddLine(BPoint(light, rect.top + 2 * u),
							BPoint(light, rect.bottom - 2 * u), knobLight);
					}
				}
				view->EndLineArray();
			} else {
				// B_VERTICAL
				float middle = u == 1 ? rect.Height() / 2
					: floorf((rect.Height() + 1 - u) / 2);

				view->BeginLineArray(6 * u);
				for (int32 i = 0; i < 3; i++) {
					for (int32 j = 0; j < u; j++) {
						const float dark = rect.top + middle
							+ kDarkOffsets[i] * u + j;
						const float light = rect.top + middle
							+ kLightOffsets[i] * u + j;
						view->AddLine(BPoint(rect.left + 2 * u, dark),
							BPoint(rect.right - 2 * u, dark), knobDark);
						view->AddLine(BPoint(rect.left + 2 * u, light),
							BPoint(rect.right - 2 * u, light), knobLight);
					}
				}
				view->EndLineArray();
			}
		}
	}

	view->PopState();
}


void
FlatControlLook::DrawScrollViewFrame(BView* view, BRect& rect,
	const BRect& updateRect, BRect verticalScrollBarFrame,
	BRect horizontalScrollBarFrame, const rgb_color& base,
	border_style borderStyle, uint32 flags, uint32 _borders)
{
	// calculate scroll corner rect before messing with the "rect"
	BRect scrollCornerFillRect(rect.right, rect.bottom,
		rect.right, rect.bottom);

	if (horizontalScrollBarFrame.IsValid())
		scrollCornerFillRect.left = horizontalScrollBarFrame.right + 1;

	if (verticalScrollBarFrame.IsValid())
		scrollCornerFillRect.top = verticalScrollBarFrame.bottom + 1;

	if (borderStyle == B_NO_BORDER) {
		if (scrollCornerFillRect.IsValid()) {
			view->SetHighColor(base);
			view->FillRect(scrollCornerFillRect);
		}
		return;
	}

	bool excludeScrollCorner = borderStyle == B_FANCY_BORDER
		&& horizontalScrollBarFrame.IsValid()
		&& verticalScrollBarFrame.IsValid();

	uint32 borders = _borders;
	if (excludeScrollCorner) {
		rect.bottom = horizontalScrollBarFrame.top;
		rect.right = verticalScrollBarFrame.left;
		borders &= ~(B_RIGHT_BORDER | B_BOTTOM_BORDER);
	}

	rgb_color scrollbarFrameColor = tint_color(base, 1.2);

	// the lines as wide as the border BScrollView leaves for them at the
	// scale: a fancy border's outer edge and frame line, or a plain frame
	const int32 frameWidth = borderStyle == B_FANCY_BORDER
		? client_line_width(1) : client_line_width(0);

	if (borderStyle == B_FANCY_BORDER)
		_DrawOuterResessedFrame(view, rect, base, 1.0, 1.0, flags, borders);

	draw_frame(view, rect, scrollbarFrameColor, scrollbarFrameColor,
		scrollbarFrameColor, scrollbarFrameColor, borders, frameWidth);

	if (excludeScrollCorner) {
		// the scroll bars lie the frame line's width inside the border
		horizontalScrollBarFrame.InsetBy(-frameWidth, -frameWidth);

		// do not overdraw the top edge
		horizontalScrollBarFrame.top += frameWidth + 1;
		borders = _borders;
		borders &= ~B_TOP_BORDER;
		_DrawOuterResessedFrame(view, horizontalScrollBarFrame, base,
			1.0, 1.0, flags, borders);
		draw_frame(view, horizontalScrollBarFrame, scrollbarFrameColor,
			scrollbarFrameColor, scrollbarFrameColor, scrollbarFrameColor,
			borders, frameWidth);

		verticalScrollBarFrame.InsetBy(-frameWidth, -frameWidth);

		// do not overdraw the left edge
		verticalScrollBarFrame.left += frameWidth + 1;
		borders = _borders;
		borders &= ~B_LEFT_BORDER;
		_DrawOuterResessedFrame(view, verticalScrollBarFrame, base,
			1.0, 1.0, flags, borders);
		draw_frame(view, verticalScrollBarFrame, scrollbarFrameColor,
			scrollbarFrameColor, scrollbarFrameColor, scrollbarFrameColor,
			borders, frameWidth);

		// exclude recessed frame
		scrollCornerFillRect.top += frameWidth;
		scrollCornerFillRect.left += frameWidth;
	}

	if (scrollCornerFillRect.IsValid()) {
		view->SetHighColor(base);
		view->FillRect(scrollCornerFillRect);
	}
}


rgb_color
FlatControlLook::SliderBarColor(const rgb_color& base)
{
	return base.IsLight() ? tint_color(ui_color(B_PANEL_BACKGROUND_COLOR), 1.05) :
		tint_color(ui_color(B_PANEL_BACKGROUND_COLOR), 0.95);
}


void
FlatControlLook::DrawSliderBar(BView* view, BRect rect, const BRect& updateRect,
	const rgb_color& base, rgb_color leftFillColor, rgb_color rightFillColor,
	float sliderScale, uint32 flags, orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	// separate the bar in two sides
	float sliderPosition;
	BRect leftBarSide = rect;
	BRect rightBarSide = rect;

	if (orientation == B_HORIZONTAL) {
		sliderPosition = floorf(rect.left + 2 + (rect.Width() - 2)
			* sliderScale);
		leftBarSide.right = sliderPosition - 1;
		rightBarSide.left = sliderPosition;
	} else {
		// NOTE: position is reverse of coords
		sliderPosition = floorf(rect.top + 2 + (rect.Height() - 2)
			* (1.0 - sliderScale));
		leftBarSide.top = sliderPosition;
		rightBarSide.bottom = sliderPosition - 1;
	}

	// fill the background for the corners, exclude the middle bar for now
	view->PushState();
	view->ClipToRect(rightBarSide);

	DrawSliderBar(view, rect, updateRect, base, leftFillColor, flags, orientation);

	view->PopState();

	view->PushState();
	view->ClipToRect(leftBarSide);

	DrawSliderBar(view, rect, updateRect, base, rightFillColor, flags,
		orientation);

	// restore the clipping constraints of the view
	view->PopState();
}


void
FlatControlLook::DrawSliderBar(BView* view, BRect rect, const BRect& updateRect,
	const rgb_color& base, rgb_color fillColor, uint32 flags,
	orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	// separate the rect into corners
	BRect leftCorner(rect);
	BRect rightCorner(rect);
	BRect barRect(rect);

	if (orientation == B_HORIZONTAL) {
		leftCorner.right = leftCorner.left + leftCorner.Height();
		rightCorner.left = rightCorner.right - rightCorner.Height();
		barRect.left += ceilf(barRect.Height() / 2);
		barRect.right -= ceilf(barRect.Height() / 2);
	} else {
		leftCorner.bottom = leftCorner.top + leftCorner.Width();
		rightCorner.top = rightCorner.bottom - rightCorner.Width();
		barRect.top += ceilf(barRect.Width() / 2);
		barRect.bottom -= ceilf(barRect.Width() / 2);
	}

	// fill the background for the corners, exclude the middle bar for now
	view->PushState();
	view->ClipToRect(rect);
	view->ClipToInverseRect(barRect);

	if ((flags & B_BLEND_FRAME) == 0) {
		view->SetHighColor(base);
		view->FillRect(rect);
	}

	// figure out the tints to be used
	float edgeLightTint;
	float edgeShadowTint;
	float frameLightTint;
	float frameShadowTint;
	float fillLightTint;
	float fillShadowTint;
	uint8 edgeLightAlpha;
	uint8 edgeShadowAlpha;
	uint8 frameLightAlpha;
	uint8 frameShadowAlpha;

	if ((flags & B_DISABLED) != 0) {
		edgeLightTint = 1.0;
		edgeShadowTint = 1.0;
		frameLightTint = 1.05;
		frameShadowTint = 1.05;
		fillLightTint = 0.8;
		fillShadowTint = 0.8;
		edgeLightAlpha = 12;
		edgeShadowAlpha = 12;
		frameLightAlpha = 40;
		frameShadowAlpha = 45;

		fillColor.red = uint8(fillColor.red * 0.4 + base.red * 0.6);
		fillColor.green = uint8(fillColor.green * 0.4 + base.green * 0.6);
		fillColor.blue = uint8(fillColor.blue * 0.4 + base.blue * 0.6);
	} else {
		edgeLightTint = 1.1;
		edgeShadowTint = 1.1;
		if (base.IsDark()) {
			frameLightTint = 0.8;
			frameShadowTint = 0.8;
		} else {
			frameLightTint = 1.2;
			frameShadowTint = 1.2;
		}
		fillLightTint = 0.85;
		fillShadowTint = 0.9;
		edgeLightAlpha = 15;
		edgeShadowAlpha = 15;
		frameLightAlpha = 102;
		frameShadowAlpha = 117;
	}

	rgb_color edgeLightColor;
	rgb_color edgeShadowColor;
	rgb_color frameLightColor;
	rgb_color frameShadowColor;
	rgb_color fillLightColor = tint_color(fillColor, fillLightTint);
	rgb_color fillShadowColor = tint_color(fillColor, fillShadowTint);

	drawing_mode oldMode = view->DrawingMode();

	if ((flags & B_BLEND_FRAME) != 0) {
		edgeLightColor = (rgb_color){ 255, 255, 255, edgeLightAlpha };
		edgeShadowColor = (rgb_color){ 0, 0, 0, edgeShadowAlpha };
		frameLightColor = (rgb_color){ 0, 0, 0, frameLightAlpha };
		frameShadowColor = (rgb_color){ 0, 0, 0, frameShadowAlpha };

		view->SetDrawingMode(B_OP_ALPHA);
	} else {
		edgeLightColor = tint_color(base, edgeLightTint);
		edgeShadowColor = tint_color(base, edgeShadowTint);
		frameLightColor = tint_color(fillColor, frameLightTint);
		frameShadowColor = tint_color(fillColor, frameShadowTint);
	}

	// each line as wide as Renku's look draws it at the scale
	const int32 edgeWidth = client_line_width(0);
	const int32 frameWidth = client_line_width(1);

	if (ShouldDraw(view, leftCorner, updateRect)) {
		if (orientation == B_HORIZONTAL) {
			draw_round_bar_corner(view, leftCorner, edgeLightColor,
				edgeShadowColor, frameLightColor, frameShadowColor,
				fillLightColor, fillShadowColor, 1.0, 1.0, 0.0, -1.0,
				orientation, edgeWidth, frameWidth);
		} else {
			draw_round_bar_corner(view, leftCorner, edgeLightColor,
				edgeShadowColor, frameLightColor, frameShadowColor,
				fillLightColor, fillShadowColor, 1.0, 1.0, -1.0, 0.0,
				orientation, edgeWidth, frameWidth);
		}
	}
	if (ShouldDraw(view, rightCorner, updateRect)) {
		if (orientation == B_HORIZONTAL) {
			draw_round_bar_corner(view, rightCorner, edgeLightColor,
				edgeShadowColor, frameLightColor, frameShadowColor,
				fillLightColor, fillShadowColor, 0.0, 1.0, -1.0, -1.0,
				orientation, edgeWidth, frameWidth);
		} else {
			draw_round_bar_corner(view, rightCorner, edgeLightColor,
				edgeShadowColor, frameLightColor, frameShadowColor,
				fillLightColor, fillShadowColor, 1.0, 0.0, -1.0, -1.0,
				orientation, edgeWidth, frameWidth);
		}
	}

	view->PopState();

	if (orientation == B_HORIZONTAL) {
		draw_frame(view, barRect, edgeShadowColor, edgeShadowColor,
			edgeLightColor, edgeLightColor, B_TOP_BORDER | B_BOTTOM_BORDER,
			edgeWidth);
		draw_frame(view, barRect, frameShadowColor, frameShadowColor,
			frameLightColor, frameLightColor, B_TOP_BORDER | B_BOTTOM_BORDER,
			frameWidth);
	} else {
		draw_frame(view, barRect, edgeShadowColor, edgeShadowColor,
			edgeLightColor, edgeLightColor, B_LEFT_BORDER | B_RIGHT_BORDER,
			edgeWidth);
		draw_frame(view, barRect, frameShadowColor, frameShadowColor,
			frameLightColor, frameLightColor, B_LEFT_BORDER | B_RIGHT_BORDER,
			frameWidth);
	}

	view->SetDrawingMode(oldMode);

	_FillGradient(view, barRect, fillColor, fillShadowTint, fillLightTint,
		orientation);
}


void
FlatControlLook::DrawSliderThumb(BView* view, BRect& rect, const BRect& updateRect,
	const rgb_color& base, uint32 flags, orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	rgb_color thumbColor = tint_color(ui_color(B_SCROLL_BAR_THUMB_COLOR), 1.0);

	// figure out frame color
	rgb_color frameLightColor;
	rgb_color frameShadowColor;
	rgb_color shadowColor;

	if (base.IsLight())
		shadowColor = tint_color(ui_color(B_CONTROL_TEXT_COLOR), 0.5);
	else
		shadowColor = tint_color(ui_color(B_CONTROL_TEXT_COLOR), 1.55);

	if ((flags & B_FOCUSED) != 0) {
		// focused
		frameLightColor = ui_color(B_KEYBOARD_NAVIGATION_COLOR);
		frameShadowColor = frameLightColor;
	} else {
		// figure out the tints to be used
		float frameLightTint;
		float frameShadowTint;

		if ((flags & B_DISABLED) != 0) {
			frameLightTint = 1.30;
			frameShadowTint = 1.35;
			shadowColor.alpha = 30;
		} else {
			frameLightTint = 1.6;
			frameShadowTint = 1.65;
		}

		frameLightColor = tint_color(base, frameLightTint);
		frameShadowColor = tint_color(base, frameShadowTint);
	}

	// the shadow and the lines a pixel wide at 100%
	const float unit = client_ui_unit();
	BRect originalRect(rect);
	rect.right -= unit;
	rect.bottom -= unit;

	draw_frame(view, rect, shadowColor, shadowColor, shadowColor, shadowColor,
		B_ALL_BORDERS, unit);

	flags &= ~B_ACTIVATED;
	flags &= ~B_FLAT;
	DrawScrollBarBackground(view, rect, updateRect, base, flags, orientation);

	// thumb edge
	if (orientation == B_HORIZONTAL) {
		rect.InsetBy(0, floorf(rect.Height() / 4));
		rect.left = floorf((rect.left + rect.right + 1 - unit) / 2);
		rect.right = rect.left + unit - 1;
		shadowColor = tint_color(thumbColor, 1.5);
		view->SetHighColor(shadowColor);
		view->FillRect(BRect(rect.left, rect.top, rect.left + unit - 1,
			rect.bottom));
		rgb_color lightColor = tint_color(thumbColor, 1.0);
		view->SetHighColor(lightColor);
		view->FillRect(BRect(rect.right - unit + 1, rect.top, rect.right,
			rect.bottom));
	} else {
		rect.InsetBy(floorf(rect.Width() / 4), 0);
		rect.top = floorf((rect.top + rect.bottom + 1 - unit) / 2);
		rect.bottom = rect.top + 2 * unit - 1;
		shadowColor = tint_color(thumbColor, 1.5);
		view->SetHighColor(shadowColor);
		view->FillRect(BRect(rect.left, rect.top, rect.right,
			rect.top + unit - 1));
		rgb_color lightColor = tint_color(thumbColor, 1.0);
		view->SetHighColor(lightColor);
		view->FillRect(BRect(rect.left, rect.bottom - unit + 1, rect.right,
			rect.bottom));
	}

	view->SetDrawingMode(B_OP_COPY);
}


void
FlatControlLook::DrawActiveTab(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders, uint32 side, int32, int32, int32, int32)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	// Snap the rectangle to pixels to avoid rounding errors.
	rect.left = floorf(rect.left);
	rect.right = floorf(rect.right);
	rect.top = floorf(rect.top);
	rect.bottom = floorf(rect.bottom);

	// save the clipping constraints of the view
	view->PushState();

	// set clipping constraints to rect
	view->ClipToRect(rect);

	rgb_color edgeShadowColor;
	rgb_color edgeLightColor;
	rgb_color frameShadowColor;
	rgb_color frameLightColor;
	rgb_color bevelShadowColor;
	rgb_color bevelLightColor;
	float tint = (base.IsDark()) ? 0.8 : 1.3;
	// each line as wide as Renku's look draws it at the scale
	const int32 edgeWidth = client_line_width(0);
	const int32 frameWidth = client_line_width(1);
	const int32 bevelWidth = client_line_width(2);
	const float inset = scaled(3);

	BGradientLinear fillGradient;
	fillGradient.SetStart(rect.LeftTop() + BPoint(inset, inset));
	fillGradient.SetEnd(rect.LeftBottom() + BPoint(inset, -inset));

	if ((flags & B_DISABLED) != 0) {
		edgeLightColor = base;
		edgeShadowColor = base;
		frameLightColor = tint_color(base, 1.0);
		frameShadowColor = tint_color(base, 1.30);
		bevelLightColor = tint_color(base, 0.8);
		bevelShadowColor = tint_color(base, 1.07);
		fillGradient.AddColor(tint_color(base, 0.85), 0);
		fillGradient.AddColor(base, 255);
	} else {
		edgeLightColor = tint_color(base, 0.95);
		edgeShadowColor = tint_color(base, 1.03);
		frameLightColor = tint_color(base, tint);
		frameShadowColor = tint_color(base, tint);
		bevelLightColor = tint_color(base, 1.0);
		bevelShadowColor = tint_color(base, 1.0);
		fillGradient.AddColor(tint_color(base, 0.95), 0);
		fillGradient.AddColor(tint_color(base, 1.0), 155);
		fillGradient.AddColor(tint_color(base, 1.0), 255);
	}

	const float kRoundCornerRadius = scaled(kRadius);

	// left top corner dimensions
	BRect leftTopCorner(rect);
	leftTopCorner.right = floorf(leftTopCorner.left + kRoundCornerRadius);
	leftTopCorner.bottom = floorf(rect.top + kRoundCornerRadius);

	// right top corner dimensions
	BRect rightTopCorner(rect);
	rightTopCorner.left = floorf(rightTopCorner.right - kRoundCornerRadius);
	rightTopCorner.bottom = floorf(rect.top + kRoundCornerRadius);

	// left bottom corner dimensions
	BRect leftBottomCorner(rect);
	leftBottomCorner.right = floorf(leftBottomCorner.left + kRoundCornerRadius);
	leftBottomCorner.top = floorf(rect.bottom - kRoundCornerRadius);

	// right bottom corner dimensions
	BRect rightBottomCorner(rect);
	rightBottomCorner.left = floorf(rightBottomCorner.right
		- kRoundCornerRadius);
	rightBottomCorner.top = floorf(rect.bottom - kRoundCornerRadius);

	BRect roundCorner[2];

	switch (side) {
		case B_TOP_BORDER:
			roundCorner[0] = leftTopCorner;
			roundCorner[1] = rightTopCorner;

			// draw the left top corner
			draw_round_corner_frame_left_top(view, leftTopCorner, updateRect,
				base, edgeShadowColor, frameLightColor, edgeWidth, frameWidth);
			draw_round_corner_background_left_top(view, leftTopCorner,
				updateRect, bevelLightColor, fillGradient, bevelWidth);
			// draw the right top corner
			draw_round_corner_frame_right_top(view, rightTopCorner, updateRect,
				base, edgeShadowColor, edgeLightColor, frameLightColor,
				frameShadowColor, edgeWidth, frameWidth);
			draw_round_corner_background_right_top(view, rightTopCorner,
				updateRect, bevelLightColor, bevelShadowColor, fillGradient,
				bevelWidth);
			break;
		case B_BOTTOM_BORDER:
			roundCorner[0] = leftBottomCorner;
			roundCorner[1] = rightBottomCorner;

			// draw the left bottom corner
			draw_round_corner_frame_left_bottom(view, leftBottomCorner,
				updateRect, base, edgeShadowColor, edgeLightColor,
				frameLightColor, frameShadowColor, edgeWidth, frameWidth);
			draw_round_corner_background_left_bottom(view, leftBottomCorner,
				updateRect, bevelLightColor, bevelShadowColor, fillGradient,
				bevelWidth);
			// draw the right bottom corner
			draw_round_corner_frame_right_bottom(view, rightBottomCorner,
				updateRect, base, edgeLightColor, frameShadowColor, edgeWidth,
				frameWidth);
			draw_round_corner_background_right_bottom(view, rightBottomCorner,
				updateRect, bevelShadowColor, fillGradient, bevelWidth);
			break;
		case B_LEFT_BORDER:
			roundCorner[0] = leftTopCorner;
			roundCorner[1] = leftBottomCorner;

			// draw the left top corner
			draw_round_corner_frame_left_top(view, leftTopCorner, updateRect,
				base, edgeShadowColor, frameLightColor, edgeWidth, frameWidth);
			draw_round_corner_background_left_top(view, leftTopCorner,
				updateRect, bevelLightColor, fillGradient, bevelWidth);
			// draw the left bottom corner
			draw_round_corner_frame_left_bottom(view, leftBottomCorner,
				updateRect, base, edgeShadowColor, edgeLightColor,
				frameLightColor, frameShadowColor, edgeWidth, frameWidth);
			draw_round_corner_background_left_bottom(view, leftBottomCorner,
				updateRect, bevelLightColor, bevelShadowColor, fillGradient,
				bevelWidth);
			break;
		case B_RIGHT_BORDER:
			roundCorner[0] = rightTopCorner;
			roundCorner[1] = rightBottomCorner;

			// draw the right top corner
			draw_round_corner_frame_right_top(view, rightTopCorner, updateRect,
				base, edgeShadowColor, edgeLightColor, frameLightColor,
				frameShadowColor, edgeWidth, frameWidth);
			draw_round_corner_background_right_top(view, rightTopCorner,
				updateRect, bevelLightColor, bevelShadowColor, fillGradient,
				bevelWidth);
			// draw the right bottom corner
			draw_round_corner_frame_right_bottom(view, rightBottomCorner,
				updateRect, base, edgeLightColor, frameShadowColor, edgeWidth,
				frameWidth);
			draw_round_corner_background_right_bottom(view, rightBottomCorner,
				updateRect, bevelShadowColor, fillGradient, bevelWidth);
			break;
	}

	// clip out the corners
	view->ClipToInverseRect(roundCorner[0]);
	view->ClipToInverseRect(roundCorner[1]);

	uint32 bordersToDraw = 0;
	switch (side) {
		case B_TOP_BORDER:
			bordersToDraw = (B_LEFT_BORDER | B_TOP_BORDER | B_RIGHT_BORDER);
			break;
		case B_BOTTOM_BORDER:
			bordersToDraw = (B_LEFT_BORDER | B_BOTTOM_BORDER | B_RIGHT_BORDER);
			break;
		case B_LEFT_BORDER:
			bordersToDraw = (B_LEFT_BORDER | B_BOTTOM_BORDER | B_TOP_BORDER);
			break;
		case B_RIGHT_BORDER:
			bordersToDraw = (B_RIGHT_BORDER | B_BOTTOM_BORDER | B_TOP_BORDER);
			break;
	}

	// draw the rest of frame and fill
	draw_frame(view, rect, edgeShadowColor, edgeShadowColor, edgeLightColor,
		edgeLightColor, borders, edgeWidth);
	if (side == B_TOP_BORDER || side == B_BOTTOM_BORDER) {
		if ((borders & B_LEFT_BORDER) == 0)
			rect.left += edgeWidth;
		if ((borders & B_RIGHT_BORDER) == 0)
			rect.right -= edgeWidth;
	} else if (side == B_LEFT_BORDER || side == B_RIGHT_BORDER) {
		if ((borders & B_TOP_BORDER) == 0)
			rect.top += edgeWidth;
		if ((borders & B_BOTTOM_BORDER) == 0)
			rect.bottom -= edgeWidth;
	}

	draw_frame(view, rect, frameLightColor, frameLightColor, frameShadowColor,
		frameShadowColor, bordersToDraw, frameWidth);

	draw_frame(view, rect, bevelLightColor, bevelLightColor, bevelShadowColor,
		bevelShadowColor, B_ALL_BORDERS, bevelWidth);

	view->FillRect(rect, fillGradient);

	// restore the clipping constraints of the view
	view->PopState();
}


void
FlatControlLook::DrawSplitter(BView* view, BRect& rect, const BRect& updateRect,
	const rgb_color& base, orientation orientation, uint32 flags,
	uint32 borders)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	rgb_color background;
	if ((flags & (B_CLICKED | B_ACTIVATED)) != 0)
		background = tint_color(base, B_DARKEN_1_TINT);
	else
		background = base;

	rgb_color light = tint_color(background, 1.9);
	rgb_color shadow = tint_color(background, 1.9);

	// frame
	if (borders != 0 && rect.Width() > 3 && rect.Height() > 3)
		DrawRaisedBorder(view, rect, updateRect, background, flags, borders);

	// the dots are blocks of the scale's whole pixels, in a strip two of
	// them wide
	const float u = client_ui_unit();

	// dots and rest of background
	if (orientation == B_HORIZONTAL) {
		if (rect.Width() > 2) {
			// background on left/right
			BRegion region(rect);
			rect.left = floorf((rect.left + rect.right + 1) / 2.0 - u);
			rect.right = rect.left + 2 * u - 1;
			region.Exclude(rect);
			view->SetHighColor(background);
			view->FillRegion(&region);
		}

		BPoint dot = rect.LeftTop();
		BPoint stop = rect.LeftBottom();
		int32 num = 1;
		while (dot.y <= stop.y) {
			rgb_color col1;
			rgb_color col2;
			switch (num) {
				case 1:
					col1 = background;
					col2 = background;
					break;
				case 2:
					col1 = shadow;
					col2 = background;
					break;
				case 3:
				default:
					col1 = background;
					col2 = light;
					num = 0;
					break;
			}
			view->SetHighColor(col1);
			view->FillRect(BRect(dot.x, dot.y, dot.x + u - 1, dot.y + u - 1),
				B_SOLID_LOW);
			view->SetHighColor(col2);
			view->FillRect(BRect(dot.x + u, dot.y, dot.x + 2 * u - 1,
				dot.y + u - 1), B_SOLID_LOW);

			// next pixel
			num++;
			dot.y += u;
		}
	} else {
		if (rect.Height() > 2) {
			// background on left/right
			BRegion region(rect);
			rect.top = floorf((rect.top + rect.bottom + 1) / 2.0 - u);
			rect.bottom = rect.top + 2 * u - 1;
			region.Exclude(rect);
			view->SetHighColor(background);
			view->FillRegion(&region);
		}

		BPoint dot = rect.LeftTop();
		BPoint stop = rect.RightTop();
		int32 num = 1;
		while (dot.x <= stop.x) {
			rgb_color col1;
			rgb_color col2;
			switch (num) {
				case 1:
					col1 = background;
					col2 = background;
					break;
				case 2:
					col1 = shadow;
					col2 = background;
					break;
				case 3:
				default:
					col1 = background;
					col2 = light;
					num = 0;
					break;
			}
			view->SetHighColor(col1);
			view->FillRect(BRect(dot.x, dot.y, dot.x + u - 1, dot.y + u - 1),
				B_SOLID_LOW);
			view->SetHighColor(col2);
			view->FillRect(BRect(dot.x, dot.y + u, dot.x + u - 1,
				dot.y + 2 * u - 1), B_SOLID_LOW);

			// next pixel
			num++;
			dot.x += u;
		}
	}
}


// #pragma mark -


void
FlatControlLook::DrawBorder(BView* view, BRect& rect, const BRect& updateRect,
	const rgb_color& base, border_style borderStyle, uint32 flags,
	uint32 borders)
{
	if (borderStyle == B_NO_BORDER)
		return;

	rgb_color scrollbarFrameColor = tint_color(base, 1.0);

	// as wide as the border BScrollView leaves for it at the scale
	draw_frame(view, rect, scrollbarFrameColor, scrollbarFrameColor,
		scrollbarFrameColor, scrollbarFrameColor, borders,
		client_line_width(0));
}


void
FlatControlLook::DrawRaisedBorder(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders)
{
	draw_frame(view, rect, base, base, base, base, borders,
		client_line_width(0));
}


void
FlatControlLook::DrawTextControlBorder(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	rgb_color invalidColor = ui_color(B_FAILURE_COLOR);
	rgb_color documentBackground = ui_color(B_DOCUMENT_BACKGROUND_COLOR);

	if ((flags & B_DISABLED) == 0 && (flags & B_FOCUSED) != 0) {
		if (base.IsDark())
			documentBackground = tint_color(documentBackground, 0.9);
		else
			documentBackground = tint_color(documentBackground, 1.5);
	}

	if ((flags & B_DISABLED) == 0 && (flags & B_INVALID) != 0)
		documentBackground = tint_color(invalidColor, 0.5);

	if ((flags & B_BLEND_FRAME) != 0) {
		drawing_mode oldMode = view->DrawingMode();
		view->SetDrawingMode(B_OP_ALPHA);

		_DrawButtonFrame(view, rect, updateRect, kRadius, kRadius, kRadius, kRadius,
			documentBackground, base, false, false, flags, borders);

		view->SetDrawingMode(oldMode);
	} else {

		_DrawButtonFrame(view, rect, updateRect, kRadius, kRadius, kRadius, kRadius,
			documentBackground, base, false, false, flags, borders);
	}
}


void
FlatControlLook::DrawGroupFrame(BView* view, BRect& rect, const BRect& updateRect,
	const rgb_color& base, uint32 borders)
{
	rgb_color frameColor = tint_color(base, 1.1);

	if (base.IsDark())
		frameColor = tint_color(base, 0.9);

	// Draws only one flat frame, a pixel wide at 100%:
	draw_frame(view, rect, frameColor, frameColor, frameColor, frameColor,
		borders, client_line_width(0));
}


void
FlatControlLook::DrawButtonWithPopUpBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders, orientation orientation)
{
	_DrawButtonBackground(view, rect, updateRect, kRadius, kRadius, kRadius, kRadius, base, true,
		flags, borders, orientation);
}


void
FlatControlLook::DrawButtonWithPopUpBackground(BView* view, BRect& rect,
	const BRect& updateRect, float radius, const rgb_color& base, uint32 flags,
	uint32 borders, orientation orientation)
{
	_DrawButtonBackground(view, rect, updateRect, radius, radius, radius,
		radius, base, true, flags, borders, orientation);
}


void
FlatControlLook::DrawButtonWithPopUpBackground(BView* view, BRect& rect,
	const BRect& updateRect, float leftTopRadius, float rightTopRadius,
	float leftBottomRadius, float rightBottomRadius, const rgb_color& base,
	uint32 flags, uint32 borders, orientation orientation)
{
	_DrawButtonBackground(view, rect, updateRect, leftTopRadius,
		rightTopRadius, leftBottomRadius, rightBottomRadius, base, true, flags,
		borders, orientation);
}


// #pragma mark -


void
FlatControlLook::_DrawButtonFrame(BView* view, BRect& rect,
	const BRect& updateRect, float leftTopRadius, float rightTopRadius,
	float leftBottomRadius, float rightBottomRadius, const rgb_color& base,
	const rgb_color& background, float contrast, float brightness,
	uint32 flags, uint32 borders)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	// radii are given at 100%; each line is as wide as the frame insets
	// leave for it at the scale
	leftTopRadius = scaled(leftTopRadius);
	rightTopRadius = scaled(rightTopRadius);
	leftBottomRadius = scaled(leftBottomRadius);
	rightBottomRadius = scaled(rightBottomRadius);
	const int32 edgeWidth = client_line_width(0);
	const int32 frameWidth = client_line_width(1);

	const rgb_color customColor = background; // custom color for borders
	rgb_color customColor2 = tint_color(ui_color(B_CONTROL_TEXT_COLOR), 0.55);

	if (customColor.IsDark())
		customColor2 = tint_color(ui_color(B_CONTROL_TEXT_COLOR), 1.55);

	// save the clipping constraints of the view
	view->PushState();

	// set clipping constraints to rect
	view->ClipToRect(rect);

	// If the button is flat and neither activated nor otherwise highlighted
	// (mouse hovering or focussed), draw it flat.
	if ((flags & B_FLAT) != 0 && (flags & (B_ACTIVATED | B_PARTIALLY_ACTIVATED)) == 0
		&& ((flags & (B_HOVER | B_FOCUSED)) == 0 || (flags & B_DISABLED) != 0)) {
		draw_frame(view, rect, background, background, background, background,
			borders, edgeWidth);
		draw_frame(view, rect, background, background, background, background,
			borders, frameWidth);
		view->PopState();
		return;
	}

	// outer edge colors
	rgb_color edgeLightColor = background;
	rgb_color edgeShadowColor = background;
	rgb_color cornerBgColor = background;

	drawing_mode oldMode = view->DrawingMode();

	if ((flags & B_DEFAULT_BUTTON) != 0) {
		// In what the button grows by, 3 pixels at 100%: a gap, then a ring
		// a pixel wide at 100%.
		float tint = (base.IsDark()) ? 1.4 : 0.8;
		const float ring = client_ui_unit();
		const float gap = client_default_button_growth() - ring;
		rect.InsetBy(gap, gap);

		cornerBgColor = tint_color(ui_color(B_WINDOW_TAB_COLOR), tint);

		view->SetHighColor(tint_color(ui_color(B_WINDOW_TAB_COLOR), tint));
		for (int32 i = 0; i < (int32)ring; i++) {
			view->StrokeRoundRect(rect, leftTopRadius, leftTopRadius);
			rect.InsetBy(1, 1);
		}
	} else {
		if ((flags & B_BLEND_FRAME) != 0) {
			// set the background color to transparent for the case
			// that we are on the desktop
			cornerBgColor.alpha = 0;
			view->SetDrawingMode(B_OP_ALPHA);
		}
	}

	// frame colors
	rgb_color frameLightColor = customColor2;
	rgb_color frameShadowColor = customColor2;

	if ((flags & B_DISABLED) != 0) {
		float tint = (base.IsDark()) ? 1.1 : 0.9;
		frameLightColor = tint_color(customColor2, tint);
		frameShadowColor = tint_color(customColor2, tint);
	}

	// rounded corners

	if ((borders & B_LEFT_BORDER) != 0 && (borders & B_TOP_BORDER) != 0
		&& leftTopRadius > 0) {
		// draw left top rounded corner
		BRect leftTopCorner(floorf(rect.left), floorf(rect.top),
			floorf(rect.left + leftTopRadius),
			floorf(rect.top + leftTopRadius));
		BRect cornerRect(leftTopCorner);
		draw_round_corner_frame_left_top(view, leftTopCorner, updateRect,
			cornerBgColor, edgeShadowColor, frameLightColor, edgeWidth,
			frameWidth);
		view->ClipToInverseRect(cornerRect);
	}

	if ((borders & B_TOP_BORDER) != 0 && (borders & B_RIGHT_BORDER) != 0
		&& rightTopRadius > 0) {
		// draw right top rounded corner
		BRect rightTopCorner(floorf(rect.right - rightTopRadius),
			floorf(rect.top), floorf(rect.right),
			floorf(rect.top + rightTopRadius));
		BRect cornerRect(rightTopCorner);
		draw_round_corner_frame_right_top(view, rightTopCorner, updateRect,
			cornerBgColor, edgeShadowColor, edgeLightColor,
			frameLightColor, frameShadowColor, edgeWidth, frameWidth);
		view->ClipToInverseRect(cornerRect);
	}

	if ((borders & B_LEFT_BORDER) != 0 && (borders & B_BOTTOM_BORDER) != 0
		&& leftBottomRadius > 0) {
		// draw left bottom rounded corner
		BRect leftBottomCorner(floorf(rect.left),
			floorf(rect.bottom - leftBottomRadius),
			floorf(rect.left + leftBottomRadius), floorf(rect.bottom));
		BRect cornerRect(leftBottomCorner);
		draw_round_corner_frame_left_bottom(view, leftBottomCorner,
			updateRect, cornerBgColor, edgeShadowColor, edgeLightColor,
			frameLightColor, frameShadowColor, edgeWidth, frameWidth);
		view->ClipToInverseRect(cornerRect);
	}

	if ((borders & B_RIGHT_BORDER) != 0 && (borders & B_BOTTOM_BORDER) != 0
		&& rightBottomRadius > 0) {
		// draw right bottom rounded corner
		BRect rightBottomCorner(floorf(rect.right - rightBottomRadius),
			floorf(rect.bottom - rightBottomRadius), floorf(rect.right),
			floorf(rect.bottom));
		BRect cornerRect(rightBottomCorner);
		draw_round_corner_frame_right_bottom(view, rightBottomCorner,
			updateRect, cornerBgColor, edgeLightColor, frameShadowColor,
			edgeWidth, frameWidth);
		view->ClipToInverseRect(cornerRect);
	}

	// draw outer edge
	if ((flags & B_DEFAULT_BUTTON) != 0) {
		_DrawOuterResessedFrame(view, rect, background, 0, 0, flags, borders);
	} else {
		if ((flags & B_FOCUSED) != 0) {
			_DrawOuterResessedFrame(view, rect, tint_color(background, 1.15),
				0, 0);
		} else
			_DrawOuterResessedFrame(view, rect, background, 0, 0, flags, borders);
	}

	view->SetDrawingMode(oldMode);

	// draw frame
	if ((flags & B_BLEND_FRAME) != 0) {
		drawing_mode oldDrawingMode = view->DrawingMode();
		view->SetDrawingMode(B_OP_ALPHA);

		draw_frame(view, rect, frameLightColor, frameLightColor,
			frameShadowColor, frameShadowColor, borders, frameWidth);

		view->SetDrawingMode(oldDrawingMode);
	} else {
		draw_frame(view, rect, frameLightColor, frameLightColor,
			frameShadowColor, frameShadowColor, borders, frameWidth);
	}

	// restore the clipping constraints of the view
	view->PopState();
}


void
FlatControlLook::_DrawOuterResessedFrame(BView* view, BRect& rect,
	const rgb_color& base, float contrast, float brightness, uint32 flags,
	uint32 borders)
{
	rgb_color edgeLightColor =  base;
	rgb_color edgeShadowColor = base;
	// as wide as the frame insets leave for it at the scale
	const int32 width = client_line_width(0);

	if ((flags & B_BLEND_FRAME) != 0) {
		// assumes the background has already been painted
		drawing_mode oldDrawingMode = view->DrawingMode();
		view->SetDrawingMode(B_OP_ALPHA);

		draw_frame(view, rect, edgeShadowColor, edgeShadowColor,
			edgeLightColor, edgeLightColor, borders, width);

		view->SetDrawingMode(oldDrawingMode);
	} else {
		draw_frame(view, rect, edgeShadowColor, edgeShadowColor,
			edgeLightColor, edgeLightColor, borders, width);
	}
}


void
FlatControlLook::_DrawButtonBackground(BView* view, BRect& rect,
	const BRect& updateRect, float leftTopRadius, float rightTopRadius,
	float leftBottomRadius, float rightBottomRadius, const rgb_color& base,
	bool popupIndicator, uint32 flags, uint32 borders, orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	// radii are given at 100%
	leftTopRadius = scaled(leftTopRadius);
	rightTopRadius = scaled(rightTopRadius);
	leftBottomRadius = scaled(leftBottomRadius);
	rightBottomRadius = scaled(rightBottomRadius);

	// save the clipping constraints of the view
	view->PushState();

	// set clipping constraints to updateRect
	view->ClipToRect(rect);

	// If the button is flat and neither activated nor otherwise highlighted
	// (mouse hovering or focussed), draw it flat.
	if ((flags & B_FLAT) != 0
		&& (flags & (B_ACTIVATED | B_PARTIALLY_ACTIVATED)) == 0
		&& ((flags & (B_HOVER | B_FOCUSED)) == 0
			|| (flags & B_DISABLED) != 0)) {
		rgb_color flatBase = base;
		if (view->Parent() != NULL)
			flatBase = view->Parent()->LowColor();
		_DrawFlatButtonBackground(view, rect, updateRect, flatBase, popupIndicator,
			flags, borders, orientation);
	} else {
		BRegion clipping(rect);
		_DrawNonFlatButtonBackground(view, rect, updateRect, clipping,
			leftTopRadius, rightTopRadius, leftBottomRadius, rightBottomRadius,
			base, popupIndicator, flags, borders, orientation);
	}

	// restore the clipping constraints of the view
	view->PopState();
}


void
FlatControlLook::_DrawNonFlatButtonBackground(BView* view, BRect& rect,
	const BRect& updateRect, BRegion& clipping, float leftTopRadius,
	float rightTopRadius, float leftBottomRadius, float rightBottomRadius,
	const rgb_color& base, bool popupIndicator, uint32 flags, uint32 borders,
	orientation orientation)
{
	// inner bevel colors
	rgb_color bevelLightColor = _BevelLightColor(base, flags);
	rgb_color bevelShadowColor = _BevelShadowColor(base, flags);

	// button background color
	rgb_color buttonBgColor = base;

	// surface top gradient
	BGradientLinear fillGradient;
	_MakeButtonGradient(fillGradient, rect, base, flags, orientation);

	// the frame's lines and the bevel's at the scale
	const int32 frameWidth = client_line_width(0) + client_line_width(1);
	const int32 bevelWidth = client_line_width(2);
	const int32 unit = (int32)client_ui_unit();

	// rounded corners

	if ((borders & B_LEFT_BORDER) != 0 && (borders & B_TOP_BORDER) != 0
		&& leftTopRadius > 0) {
		// draw left top rounded corner
		BRect leftTopCorner(floorf(rect.left), floorf(rect.top),
			floorf(rect.left + leftTopRadius - frameWidth),
			floorf(rect.top + leftTopRadius - frameWidth));
		clipping.Exclude(leftTopCorner);
		BRect cornerRect(leftTopCorner);
		draw_round_corner_background_left_top(view, leftTopCorner, updateRect,
			bevelLightColor, fillGradient, bevelWidth);
		view->ClipToInverseRect(cornerRect);
	}

	if ((borders & B_TOP_BORDER) != 0 && (borders & B_RIGHT_BORDER) != 0
		&& rightTopRadius > 0) {
		// draw right top rounded corner
		BRect rightTopCorner(floorf(rect.right - rightTopRadius + frameWidth),
			floorf(rect.top), floorf(rect.right),
			floorf(rect.top + rightTopRadius - frameWidth));
		clipping.Exclude(rightTopCorner);
		BRect cornerRect(rightTopCorner);
		draw_round_corner_background_right_top(view, rightTopCorner,
			updateRect, bevelLightColor, bevelShadowColor, fillGradient,
			bevelWidth);
		view->ClipToInverseRect(cornerRect);
	}

	if ((borders & B_LEFT_BORDER) != 0 && (borders & B_BOTTOM_BORDER) != 0
		&& leftBottomRadius > 0) {
		// draw left bottom rounded corner
		BRect leftBottomCorner(floorf(rect.left),
			floorf(rect.bottom - leftBottomRadius + frameWidth),
			floorf(rect.left + leftBottomRadius - frameWidth),
			floorf(rect.bottom));
		clipping.Exclude(leftBottomCorner);
		BRect cornerRect(leftBottomCorner);
		draw_round_corner_background_left_bottom(view, leftBottomCorner,
			updateRect, bevelLightColor, bevelShadowColor, fillGradient,
			bevelWidth);
		view->ClipToInverseRect(cornerRect);
	}

	if ((borders & B_RIGHT_BORDER) != 0 && (borders & B_BOTTOM_BORDER) != 0
		&& rightBottomRadius > 0) {
		// draw right bottom rounded corner
		BRect rightBottomCorner(
			floorf(rect.right - rightBottomRadius + frameWidth),
			floorf(rect.bottom - rightBottomRadius + frameWidth),
			floorf(rect.right), floorf(rect.bottom));
		clipping.Exclude(rightBottomCorner);
		BRect cornerRect(rightBottomCorner);
		draw_round_corner_background_right_bottom(view, rightBottomCorner,
			updateRect, bevelShadowColor, fillGradient, bevelWidth);
		view->ClipToInverseRect(cornerRect);
	}

	// draw inner bevel

	if ((flags & B_ACTIVATED) != 0) {
		// shadow, then a softer one, along the left and top borders
		draw_frame(view, rect, buttonBgColor, buttonBgColor, buttonBgColor,
			buttonBgColor, borders & (B_LEFT_BORDER | B_TOP_BORDER),
			bevelWidth);
		draw_frame(view, rect, buttonBgColor, buttonBgColor, buttonBgColor,
			buttonBgColor, borders & (B_LEFT_BORDER | B_TOP_BORDER),
			client_line_width(3));
	} else {
		draw_frame(view, rect,
			buttonBgColor, buttonBgColor,
			buttonBgColor, buttonBgColor,
			buttonBgColor, buttonBgColor, borders, bevelWidth);
	}

	if (popupIndicator) {
		BRect indicatorRect(rect);
		rect.right -= scaled(kButtonPopUpIndicatorWidth);
		indicatorRect.left = rect.right + 1 + 2 * unit;
			// 2 pixels at 100% for the separator

		// Even when depressed we want the pop-up indicator background and
		// separator to cover the area up to the top.
		if ((flags & B_ACTIVATED) != 0)
			indicatorRect.top -= bevelWidth;

		// draw the separator
		rgb_color separatorBaseColor = base;
		if ((flags & B_ACTIVATED) != 0)
			separatorBaseColor = tint_color(base, B_DARKEN_1_TINT);

		// rgb_color separatorLightColor = tint_color(base, B_DARKEN_1_TINT);
		rgb_color separatorShadowColor = tint_color(base, B_DARKEN_1_TINT);

		view->SetHighColor(separatorShadowColor);
		view->FillRect(BRect(indicatorRect.left - 2 * unit, indicatorRect.top,
			indicatorRect.left - 1, indicatorRect.bottom));

		// draw background and pop-up marker
		_DrawMenuFieldBackgroundInside(view, indicatorRect, updateRect,
			scaled(kRadius), rightTopRadius, scaled(kRadius),
			rightBottomRadius, base, flags, 0);

		if ((flags & B_ACTIVATED) != 0)
			indicatorRect.top += bevelWidth;

		_DrawPopUpMarker(view, indicatorRect, ui_color(B_MENU_ITEM_TEXT_COLOR), flags);
	}

	// fill in the background
	view->FillRect(rect, fillGradient);
}


void
FlatControlLook::_DrawPopUpMarker(BView* view, const BRect& rect,
	const rgb_color& base, uint32 flags)
{
	BPoint center(roundf((rect.left + rect.right) / 2.0),
		roundf((rect.top + rect.bottom) / 2.0));
	// its size at 100%, scaled
	const float scale = std::max(1.0f, client_ui_scale());
	BPoint triangle[3];
	triangle[0] = center + BPoint(-2.5 * scale, -0.5 * scale);
	triangle[1] = center + BPoint(2.5 * scale, -0.5 * scale);
	triangle[2] = center + BPoint(0.0, 2.0 * scale);

	uint32 viewFlags = view->Flags();
	view->SetFlags(viewFlags | B_SUBPIXEL_PRECISE);

	rgb_color markColor;
	if ((flags & B_DISABLED) != 0)
		markColor = tint_color(base, 1.0);
	else
		markColor = tint_color(base, 1.0);

	view->SetHighColor(markColor);
	view->FillTriangle(triangle[0], triangle[1], triangle[2]);

	view->SetFlags(viewFlags);
}


void
FlatControlLook::_DrawMenuFieldBackgroundOutside(BView* view, BRect& rect,
	const BRect& updateRect, float leftTopRadius, float rightTopRadius,
	float leftBottomRadius, float rightBottomRadius, const rgb_color& base,
	bool popupIndicator, uint32 flags)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	// radii are given at 100%
	leftTopRadius = scaled(leftTopRadius);
	rightTopRadius = scaled(rightTopRadius);
	leftBottomRadius = scaled(leftBottomRadius);
	rightBottomRadius = scaled(rightBottomRadius);

	if (popupIndicator) {
		rgb_color indicatorColor;
		if (base.IsDark())
			indicatorColor = tint_color(base, 0.95);
		else
			indicatorColor = tint_color(base, 1.05);
		// its width at 100%, scaled
		const float indicatorWidth = scaled(kButtonPopUpIndicatorWidth);
		const float spacing = (indicatorWidth <= 11.0f) ? 1.0f : roundf(indicatorWidth / 11.0f);

		BRect leftRect(rect);
		leftRect.right -= indicatorWidth - spacing;

		BRect rightRect(rect);
		rightRect.left = rightRect.right - (indicatorWidth - spacing * 2);

		_DrawMenuFieldBackgroundInside(view, leftRect, updateRect, leftTopRadius, 0.0f,
			leftBottomRadius, 0.0f, base, flags, B_LEFT_BORDER | B_TOP_BORDER | B_BOTTOM_BORDER);

		_DrawMenuFieldBackgroundInside(view, rightRect, updateRect, 0.0f, rightTopRadius, 0.0f,
			rightBottomRadius, indicatorColor, flags,
			B_TOP_BORDER | B_RIGHT_BORDER | B_BOTTOM_BORDER);

		_DrawPopUpMarker(view, rightRect, ui_color(B_MENU_ITEM_TEXT_COLOR), flags);

		// draw a line on the left of the popup frame
		rgb_color bevelShadowColor = tint_color(indicatorColor, 1.3);
		if (base.IsDark())
			bevelShadowColor = tint_color(indicatorColor, 0.9);
		view->SetHighColor(bevelShadowColor);

		BPoint leftTopCorner(floorf(rightRect.left - spacing), floorf(rightRect.top - spacing));
		BPoint leftBottomCorner(floorf(rightRect.left - spacing),
			floorf(rightRect.bottom + spacing));

		for (float i = 0; i < spacing; i++)
			view->StrokeLine(leftTopCorner + BPoint(i, 0), leftBottomCorner + BPoint(i, 0));

		rect = leftRect;
	} else {
		_DrawMenuFieldBackgroundInside(view, rect, updateRect, leftTopRadius,
			rightTopRadius, leftBottomRadius, rightBottomRadius, base, flags,
			B_TOP_BORDER | B_RIGHT_BORDER | B_BOTTOM_BORDER);
	}
}


void
FlatControlLook::_DrawMenuFieldBackgroundInside(BView* view, BRect& rect,
	const BRect& updateRect, float leftTopRadius, float rightTopRadius,
	float leftBottomRadius, float rightBottomRadius, const rgb_color& base,
	uint32 flags, uint32 borders)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	// save the clipping constraints of the view
	view->PushState();

	// set clipping constraints to rect
	view->ClipToRect(rect);

	// frame colors
	rgb_color frameLightColor  = base;
	rgb_color frameShadowColor = base;

	// indicator background color
	rgb_color indicatorBase;
	if ((borders & B_LEFT_BORDER) != 0)
		indicatorBase = base;
	else {
		if ((flags & B_DISABLED) != 0)
			indicatorBase = tint_color(base, 1.05);
		else
			indicatorBase = tint_color(base, 1.12);
	}

	// bevel colors
	rgb_color cornerColor = tint_color(indicatorBase, 0.85);
	rgb_color bevelColor1 = tint_color(indicatorBase, 0.3);
	rgb_color bevelColor2 = tint_color(indicatorBase, 0.5);
	rgb_color bevelColor3 = tint_color(indicatorBase, 1.03);

	if ((flags & B_DISABLED) != 0) {
		cornerColor = tint_color(indicatorBase, 1.0);
		bevelColor1 = tint_color(indicatorBase, 1.0);
		bevelColor2 = tint_color(indicatorBase, 1.0);
		bevelColor3 = tint_color(indicatorBase, 1.0);
	} else {
		cornerColor = tint_color(indicatorBase, 1.0);
		bevelColor1 = tint_color(indicatorBase, 1.0);
		bevelColor2 = tint_color(indicatorBase, 1.0);
		bevelColor3 = tint_color(indicatorBase, 1.0);
	}

	// surface top gradient
	BGradientLinear fillGradient;
	_MakeButtonGradient(fillGradient, rect, indicatorBase, flags);

	// the frame's lines (the frame line drawn again) and the bevel's at the
	// scale
	const int32 lineWidth = client_line_width(1);
	const int32 frameWidth = client_line_width(0) + lineWidth;
	const int32 bevelWidth = client_line_width(2);

	// rounded corners

	if ((borders & B_LEFT_BORDER) != 0 && (borders & B_TOP_BORDER) != 0
		&& leftTopRadius > 0) {
		// draw left top rounded corner
		BRect leftTopCorner(floorf(rect.left), floorf(rect.top),
			floorf(rect.left + leftTopRadius - frameWidth),
			floorf(rect.top + leftTopRadius - frameWidth));
		BRect cornerRect(leftTopCorner);

		view->PushState();
		view->ClipToRect(cornerRect);

		BRect ellipseRect(leftTopCorner);
		ellipseRect.InsetBy(-lineWidth, -lineWidth);
		ellipseRect.right = ellipseRect.left + ellipseRect.Width() * 2;
		ellipseRect.bottom = ellipseRect.top + ellipseRect.Height() * 2;

		// draw the frame (again)
		view->SetHighColor(frameLightColor);
		view->FillEllipse(ellipseRect);

		// draw the bevel and background
		draw_round_corner_background_left_top(view, leftTopCorner,
			updateRect, bevelColor1, fillGradient, bevelWidth);

		view->PopState();
		view->ClipToInverseRect(cornerRect);
	}

	if ((borders & B_TOP_BORDER) != 0 && (borders & B_RIGHT_BORDER) != 0
		&& rightTopRadius > 0) {
		// draw right top rounded corner
		BRect rightTopCorner(floorf(rect.right - rightTopRadius + frameWidth),
			floorf(rect.top), floorf(rect.right),
			floorf(rect.top + rightTopRadius - frameWidth));
		BRect cornerRect(rightTopCorner);

		view->PushState();
		view->ClipToRect(cornerRect);

		BRect ellipseRect(rightTopCorner);
		ellipseRect.InsetBy(-lineWidth, -lineWidth);
		ellipseRect.left = ellipseRect.right - ellipseRect.Width() * 2;
		ellipseRect.bottom = ellipseRect.top + ellipseRect.Height() * 2;

		// draw the frame (again)
		if (frameLightColor == frameShadowColor) {
			view->SetHighColor(frameLightColor);
			view->FillEllipse(ellipseRect);
		} else {
			BGradientLinear gradient;
			gradient.AddColor(frameLightColor, 0);
			gradient.AddColor(frameShadowColor, 255);
			gradient.SetStart(rightTopCorner.LeftTop());
			gradient.SetEnd(rightTopCorner.RightBottom());
			view->FillEllipse(ellipseRect, gradient);
		}

		// draw the bevel and background
		draw_round_corner_background_right_top(view, rightTopCorner,
			updateRect, bevelColor1, bevelColor3, fillGradient, bevelWidth);

		view->PopState();
		view->ClipToInverseRect(cornerRect);
	}

	if ((borders & B_LEFT_BORDER) != 0 && (borders & B_BOTTOM_BORDER) != 0
		&& leftBottomRadius > 0) {
		// draw left bottom rounded corner
		BRect leftBottomCorner(floorf(rect.left),
			floorf(rect.bottom - leftBottomRadius + frameWidth),
			floorf(rect.left + leftBottomRadius - frameWidth),
			floorf(rect.bottom));
		BRect cornerRect(leftBottomCorner);

		view->PushState();
		view->ClipToRect(cornerRect);

		BRect ellipseRect(leftBottomCorner);
		ellipseRect.InsetBy(-lineWidth, -lineWidth);
		ellipseRect.right = ellipseRect.left + ellipseRect.Width() * 2;
		ellipseRect.top = ellipseRect.bottom - ellipseRect.Height() * 2;

		// draw the frame (again)
		if (frameLightColor == frameShadowColor) {
			view->SetHighColor(frameLightColor);
			view->FillEllipse(ellipseRect);
		} else {
			BGradientLinear gradient;
			gradient.AddColor(frameLightColor, 0);
			gradient.AddColor(frameShadowColor, 255);
			gradient.SetStart(leftBottomCorner.LeftTop());
			gradient.SetEnd(leftBottomCorner.RightBottom());
			view->FillEllipse(ellipseRect, gradient);
		}

		// draw the bevel and background
		draw_round_corner_background_left_bottom(view, leftBottomCorner,
			updateRect, bevelColor2, bevelColor3, fillGradient, bevelWidth);

		view->PopState();
		view->ClipToInverseRect(cornerRect);
	}

	if ((borders & B_RIGHT_BORDER) != 0 && (borders & B_BOTTOM_BORDER) != 0
		&& rightBottomRadius > 0) {
		// draw right bottom rounded corner
		BRect rightBottomCorner(floorf(rect.right - rightBottomRadius + frameWidth),
			floorf(rect.bottom - rightBottomRadius + frameWidth), floorf(rect.right),
			floorf(rect.bottom));
		BRect cornerRect(rightBottomCorner);

		view->PushState();
		view->ClipToRect(cornerRect);

		BRect ellipseRect(rightBottomCorner);
		ellipseRect.InsetBy(-lineWidth, -lineWidth);
		ellipseRect.left = ellipseRect.right - ellipseRect.Width() * 2;
		ellipseRect.top = ellipseRect.bottom - ellipseRect.Height() * 2;

		// draw the frame (again)
		view->SetHighColor(frameShadowColor);
		view->FillEllipse(ellipseRect);

		// draw the bevel and background
		draw_round_corner_background_right_bottom(view, rightBottomCorner,
			updateRect, bevelColor3, fillGradient, bevelWidth);

		view->PopState();
		view->ClipToInverseRect(cornerRect);
	}

	// draw the bevel
	draw_frame(view, rect,
		bevelColor2, bevelColor1,
		bevelColor3, bevelColor3,
		cornerColor, cornerColor,
		borders, bevelWidth);

	// fill in the background
	view->FillRect(rect, fillGradient);

	// restore the clipping constraints of the view
	view->PopState();
}

rgb_color
FlatControlLook::_EdgeLightColor(const rgb_color& base, float contrast,
	float brightness, uint32 flags)
{
	return base;
}


rgb_color
FlatControlLook::_EdgeShadowColor(const rgb_color& base, float contrast,
	float brightness, uint32 flags)
{
	return base;
}




rgb_color
FlatControlLook::_BevelLightColor(const rgb_color& base, uint32 flags)
{
	rgb_color bevelLightColor = tint_color(base, 1.0);
	return bevelLightColor;
}


rgb_color
FlatControlLook::_BevelShadowColor(const rgb_color& base, uint32 flags)
{
	rgb_color bevelShadowColor = tint_color(base, 1.0);
	return bevelShadowColor;
}


void
FlatControlLook::_MakeGradient(BGradientLinear& gradient, const BRect& rect,
	const rgb_color& base, float topTint, float bottomTint,
	orientation orientation) const
{
	gradient.AddColor(tint_color(base, 0.97), 0);
	gradient.AddColor(tint_color(base, 1.0), 255);
	gradient.SetStart(rect.LeftTop());
	if (orientation == B_HORIZONTAL)
		gradient.SetEnd(rect.LeftBottom());
	else
		gradient.SetEnd(rect.RightTop());
}


void
FlatControlLook::_MakeGlossyGradient(BGradientLinear& gradient, const BRect& rect,
	const rgb_color& base, float topTint, float middle1Tint,
	float middle2Tint, float bottomTint,
	orientation orientation) const
{
	gradient.AddColor(tint_color(base, topTint), 0);
	gradient.AddColor(tint_color(base, bottomTint), 255);
	gradient.SetStart(rect.LeftTop());
	if (orientation == B_HORIZONTAL)
		gradient.SetEnd(rect.LeftBottom());
	else
		gradient.SetEnd(rect.RightTop());
}


void
FlatControlLook::_MakeButtonGradient(BGradientLinear& gradient, BRect& rect,
	const rgb_color& base, uint32 flags, orientation orientation) const
{
	float topTint = 0.99;
	float middleTint1 = 1.0;
	float middleTint2 = 1.0;
	float bottomTint = 1.1;

	if ((flags & B_ACTIVATED) != 0) {
		topTint = 1.1;
		bottomTint = 1.1;
	}

	if ((flags & B_DISABLED) != 0) {
		topTint = (topTint + B_NO_TINT) / 2;
		middleTint1 = (middleTint1 + B_NO_TINT) / 2;
		middleTint2 = (middleTint2 + B_NO_TINT) / 2;
		bottomTint = (bottomTint + B_NO_TINT) / 2;
	} else if ((flags & B_HOVER) != 0) {
		topTint = 1.0;
		middleTint1 = 1.0;
		middleTint2 = 1.0;
		bottomTint = 1.0;
	}

	if ((flags & B_ACTIVATED) != 0) {
		_MakeGradient(gradient, rect, base, topTint, bottomTint, orientation);
	} else {
		_MakeGlossyGradient(gradient, rect, base, topTint, middleTint1,
			middleTint2, bottomTint, orientation);
	}
}


} // bprivate


extern "C" BControlLook* (instantiate_control_look)(image_id id)
{
	return new (std::nothrow)BPrivate::FlatControlLook();
}
