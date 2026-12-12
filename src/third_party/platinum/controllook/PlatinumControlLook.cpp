/*
 * Copyright 2026, idumych.
 * Distributed under the terms of the GNU General Public License, version 3 or
 * later (see ../LICENSE).
 *
 * See PlatinumControlLook.h.
 */


#include "PlatinumControlLook.h"

#include <algorithm>
#include <cmath>
#include <new>
#include <Bitmap.h>
#include <string.h>

#include <Button.h>
#include <GradientLinear.h>
#include <InterfaceDefs.h>
#include <Rect.h>
#include <TabView.h>
#include <View.h>

#include "MenuFieldFrame.h"
#include "UIScale.h"


namespace BPrivate {


#define GREY(level) { level, level, level, 255 }

static const rgb_color kBlack = GREY(0);
static const rgb_color kWhite = GREY(0xff);

// a button, from the outline in
static const rgb_color kFace = GREY(0xdd);
static const rgb_color kSoftOutline = GREY(0x22);
static const rgb_color kShade = GREY(0x77);
static const rgb_color kSoftShade = GREY(0xaa);
static const rgb_color kPressedFace = GREY(0x66);
static const rgb_color kPressedLine = GREY(0x55);
static const rgb_color kPressedLight = GREY(0x88);
static const rgb_color kDisabledOutline = GREY(0x99);

static const rgb_color kLavenderLight = { 0xcc, 0xcc, 0xff, 255 };
static const rgb_color kLavender = { 0x99, 0x99, 0xff, 255 };
static const rgb_color kLavenderShade = { 0x66, 0x66, 0xcc, 255 };
static const rgb_color kDeepBlue = { 0x33, 0x33, 0x99, 255 };

static const rgb_color kTrough = GREY(0xaa);
static const rgb_color kTroughShade = GREY(0x88);
static const rgb_color kGutter = GREY(0xbb);
static const rgb_color kFieldShade = GREY(0x88);
static const rgb_color kEtch = { 0xf9, 0xf9, 0xfe, 255 };
static const rgb_color kInactiveTab = GREY(0xcc);
static const rgb_color kHeader = { 0xd5, 0xd6, 0xd5, 255 };
static const rgb_color kHeaderShade = GREY(0xa9);
static const rgb_color kBarDark = { 0x38, 0x38, 0x9b, 255 };
static const rgb_color kBarLight = { 0xe9, 0xe9, 0xec, 255 };

static const float kButtonRadius = 2;
static const float kIndicatorWidth = 11;
static const float kTabSlope = 3;


static rgb_color
mix(rgb_color a, rgb_color b, float amount)
{
	rgb_color result;
	result.red = (uint8)roundf(a.red + (b.red - a.red) * amount);
	result.green = (uint8)roundf(a.green + (b.green - a.green) * amount);
	result.blue = (uint8)roundf(a.blue + (b.blue - a.blue) * amount);
	result.alpha = 255;
	return result;
}


/*!	A rounded rectangle set row by row, so that its corners are crisp steps. */
static void
fill_rounded(BView* view, BRect rect, float radius, const rgb_color& color,
	float unit = 1)
{
	if (!rect.IsValid())
		return;

	// the steps of its corners are unit pixels square
	view->SetHighColor(color);
	const int32 rows = (int32)std::min(radius,
		floorf((rect.Height() + 1) / 2 / unit));
	const float u = unit;
	for (int32 row = 0; row < rows; row++) {
		const float inset = (rows - row) * u;
		view->FillRect(BRect(rect.left + inset, rect.top + row * u,
			rect.right - inset, rect.top + row * u + u - 1));
		view->FillRect(BRect(rect.left + inset, rect.bottom - row * u - u + 1,
			rect.right - inset, rect.bottom - row * u));
	}
	if (rect.top + rows * u <= rect.bottom - rows * u) {
		view->FillRect(BRect(rect.left, rect.top + rows * u, rect.right,
			rect.bottom - rows * u));
	}
}


/*!	The light along a rectangle's top and left, and the shade along its bottom and
	right, so that it stands up from what's behind it.
*/
static void
bevel(BView* view, const BRect& rect, const rgb_color& light,
	const rgb_color& shade, float unit = 1)
{
	// its lines unit pixels wide
	const PixelGrid g(rect, unit);
	view->SetHighColor(light);
	view->FillRect(BRect(g.Left(0), g.Top(0), g.Right(1), g.TopEnd(0)));
	view->FillRect(BRect(g.Left(0), g.Top(0), g.LeftEnd(0), g.Bottom(1)));
	view->SetHighColor(shade);
	view->FillRect(BRect(g.Left(0), g.BottomStart(0), g.Right(0), g.Bottom(0)));
	view->FillRect(BRect(g.RightStart(0), g.Top(0), g.Right(0), g.Bottom(0)));
}


//!	A rectangle's outline, \a width pixels wide, in the high colour.
static void
stroke_rect(BView* view, const BRect& rect, float width)
{
	for (int32 i = 0; i < (int32)width; i++)
		view->StrokeRect(rect.InsetByCopy(i, i));
}


/*!	Two small arrows, one above the other: a Platinum pop-up menu's. */
static void
draw_updown_arrows(BView* view, const BRect& area, const rgb_color& color,
	float unit = 1)
{
	// each of its pixels unit pixels square, around the same middle
	const float u = unit;
	const float centre = floorf((area.left + area.right + 1 - u) / 2);
	const float middle = floorf((area.top + area.bottom + 1 - u) / 2);
	view->SetHighColor(color);
	for (int32 row = 0; row < 3; row++) {
		const float half = row * u;
		view->FillRect(BRect(centre - half, middle + (row - 4) * u,
			centre + half + 2 * u - 1, middle + (row - 3) * u - 1));
		view->FillRect(BRect(centre - half, middle + (5 - row) * u,
			centre + half + 2 * u - 1, middle + (6 - row) * u - 1));
	}
}


static void
draw_arrow(BView* view, const BRect& rect, int32 direction, const rgb_color& color,
	float unit = 1)
{
	// each of its pixels unit pixels square, around the same middle
	const float u = unit;
	view->SetHighColor(color);
	const float centreX = floorf((rect.left + rect.right + 1 - u) / 2);
	const float centreY = floorf((rect.top + rect.bottom + 1 - u) / 2);
	for (int32 step = 0; step < 4; step++) {
		const float at = (step - 2) * u;
		const float half = step * u;
		switch (direction) {
			case BControlLook::B_UP_ARROW:
				view->FillRect(BRect(centreX - half, centreY + at,
					centreX + half + 2 * u - 1, centreY + at + u - 1));
				break;
			case BControlLook::B_DOWN_ARROW:
				view->FillRect(BRect(centreX - half, centreY - at + u,
					centreX + half + 2 * u - 1, centreY - at + 2 * u - 1));
				break;
			case BControlLook::B_LEFT_ARROW:
				view->FillRect(BRect(centreX + at, centreY - half,
					centreX + at + u - 1, centreY + half + 2 * u - 1));
				break;
			case BControlLook::B_RIGHT_ARROW:
				view->FillRect(BRect(centreX - at + u, centreY - half,
					centreX - at + 2 * u - 1, centreY + half + 2 * u - 1));
				break;
		}
	}
}



/*!	Draws a tab, or the line the tabs sit on, on another side of a tab view as
	it is drawn on the top: into a bitmap of the top side's shape, whose pixels
	are then copied into place flipped for the bottom side and turned for the
	left and right. Inset() turns the top side's insets back for the label.
*/
class TabSide {
public:
	TabSide(const BRect& rect, uint32 side)
		:
		fSide(side),
		fWidth((int32)rect.IntegerWidth() + 1),
		fHeight((int32)rect.IntegerHeight() + 1),
		fBitmap(NULL),
		fView(NULL)
	{
		const bool turned = side == BTabView::kLeftSide
			|| side == BTabView::kRightSide;
		fRect = turned ? BRect(0, 0, fHeight - 1, fWidth - 1)
			: BRect(0, 0, fWidth - 1, fHeight - 1);
		fStart = fRect;
		fBitmap = new(std::nothrow) BBitmap(fRect, B_RGBA32, true);
		if (fBitmap == NULL || fBitmap->InitCheck() != B_OK)
			return;
		memset(fBitmap->Bits(), 0, fBitmap->BitsLength());
		fView = new BView(fRect, "tab", 0, B_WILL_DRAW);
		fBitmap->AddChild(fView);
		fBitmap->Lock();
	}

	~TabSide()
	{
		if (fView != NULL)
			fBitmap->Unlock();
		delete fBitmap;
	}

	bool IsValid() const
	{
		return fView != NULL;
	}

	BView* View() const
	{
		return fView;
	}

	BRect& Rect()
	{
		return fRect;
	}

	//!	Copies what was drawn into view, at rect, turned the right way.
	void Draw(BView* view, const BRect& rect)
	{
		fView->Sync();
		BBitmap out(BRect(0, 0, fWidth - 1, fHeight - 1), B_RGBA32);
		if (out.InitCheck() != B_OK)
			return;
		const uint32* source = (const uint32*)fBitmap->Bits();
		const int32 sourceRow = fBitmap->BytesPerRow() / 4;
		uint32* target = (uint32*)out.Bits();
		const int32 targetRow = out.BytesPerRow() / 4;
		for (int32 y = 0; y < fHeight; y++) {
			for (int32 x = 0; x < fWidth; x++) {
				int32 sx, sy;
				switch (fSide) {
					case BTabView::kBottomSide:
						sx = x;
						sy = fHeight - 1 - y;
						break;
					case BTabView::kLeftSide:
						sx = y;
						sy = x;
						break;
					default:
						sx = y;
						sy = fWidth - 1 - x;
						break;
				}
				target[y * targetRow + x] = source[sy * sourceRow + sx];
			}
		}
		view->PushState();
		view->SetDrawingMode(B_OP_ALPHA);
		view->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
		view->DrawBitmap(&out, rect.LeftTop());
		view->PopState();
	}

	void Inset(BRect& rect) const
	{
		const float left = fRect.left - fStart.left;
		const float top = fRect.top - fStart.top;
		const float right = fStart.right - fRect.right;
		const float bottom = fStart.bottom - fRect.bottom;
		switch (fSide) {
			case BTabView::kBottomSide:
				rect.left += left;
				rect.right -= right;
				rect.top += bottom;
				rect.bottom -= top;
				break;
			case BTabView::kLeftSide:
				rect.left += top;
				rect.right -= bottom;
				rect.top += left;
				rect.bottom -= right;
				break;
			default:
				rect.right -= top;
				rect.left += bottom;
				rect.top += left;
				rect.bottom -= right;
				break;
		}
	}

private:
	uint32		fSide;
	int32		fWidth;
	int32		fHeight;
	BBitmap*	fBitmap;
	BView*		fView;
	BRect		fRect;
	BRect		fStart;
};

//	#pragma mark -


PlatinumControlLook::PlatinumControlLook()
{
}


PlatinumControlLook::~PlatinumControlLook()
{
}


//	#pragma mark - buttons


void
PlatinumControlLook::DrawButtonFrame(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base,
	const rgb_color& background, uint32 flags, uint32 borders)
{
	const bool isDefault = (flags & B_DEFAULT_BUTTON) != 0;
	// what a default button grows by, 3 at 100%
	const float growth = isDefault ? client_default_button_growth() : 0;
	// the outline is two pixels wide at 100%
	const float unit = client_ui_unit();
	const float inset = 2 * unit + growth;

	if (!ShouldDraw(view, rect, updateRect)) {
		rect.InsetBy(inset, inset);
		return;
	}

	view->PushState();
	view->ClipToRect(rect);

	// a frame that's been split carries its shape on past what's open
	BRect shape(rect);
	if ((borders & B_LEFT_BORDER) == 0)
		shape.left -= (kButtonRadius + 1) * unit;
	if ((borders & B_RIGHT_BORDER) == 0)
		shape.right += (kButtonRadius + 1) * unit;
	if ((borders & B_TOP_BORDER) == 0)
		shape.top -= (kButtonRadius + 1) * unit;
	if ((borders & B_BOTTOM_BORDER) == 0)
		shape.bottom += (kButtonRadius + 1) * unit;

	const bool disabled = (flags & B_DISABLED) != 0;
	const rgb_color outline = disabled ? kDisabledOutline : kSoftOutline;

	// a default button's thick ring, two pixels at 100%, with a pixel of the
	// panel showing inside it
	if (isDefault) {
		const float gap = unit;
		const float ring = std::max(1.0f, growth - gap);
		fill_rounded(view, shape, kButtonRadius + ring, outline);
		fill_rounded(view, shape.InsetByCopy(ring, ring), kButtonRadius,
			background);
		shape.InsetBy(growth, growth);
	}

	fill_rounded(view, shape, kButtonRadius, outline, unit);

	view->PopState();

	rect.InsetBy(inset, inset);
}


void
PlatinumControlLook::DrawButtonBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders, orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect)) {
		rect.InsetBy(1, 1);
		return;
	}

	view->PushState();
	view->ClipToRect(rect);

	// Tracker's column headers are drawn as a button's background; the view's
	// name is the only thing that tells them from any other button
	if (view->Name() != NULL && strcmp(view->Name(), "TitleView") == 0) {
		view->SetHighColor((flags & B_ACTIVATED) != 0
			? mix(kHeader, kBlack, 0.1f) : kHeader);
		view->FillRect(rect);
		view->SetHighColor(kWhite);
		view->FillRect(BRect(rect.left, rect.top, rect.right, rect.top));
		view->SetHighColor(kHeaderShade);
		view->FillRect(BRect(rect.left, rect.bottom, rect.right, rect.bottom));
		view->SetHighColor(kBlack);
		view->FillRect(BRect(rect.left, rect.bottom + 1, rect.right,
			rect.bottom + 1));
		view->PopState();
		return;
	}

	const bool disabled = (flags & B_DISABLED) != 0;
	const bool pressed = (flags & (B_ACTIVATED | B_PARTIALLY_ACTIVATED)) != 0;
	// the bevels' lines are a pixel wide at 100%
	const float unit = client_ui_unit();

	if (pressed) {
		view->SetHighColor(kPressedFace);
		view->FillRect(rect);
		bevel(view, rect, kPressedLine, kPressedLight, unit);
	} else if (disabled) {
		view->SetHighColor(kFace);
		view->FillRect(rect);
	} else {
		view->SetHighColor(kFace);
		view->FillRect(rect);
		BRect ring(rect);
		bevel(view, ring, kWhite, kShade, unit);
		ring.InsetBy(unit, unit);
		if (ring.IsValid())
			bevel(view, ring, kFace, kSoftShade, unit);
	}

	view->PopState();

	rect.InsetBy(unit, unit);
}


void
PlatinumControlLook::DrawButtonWithPopUpBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders, orientation orientation)
{
	BRect area(rect);
	DrawButtonBackground(view, rect, updateRect, base, flags, borders,
		orientation);

	// each pixel of the arrows a block unit pixels square
	const float unit = client_ui_unit();
	view->PushState();
	view->ClipToRect(area);
	draw_updown_arrows(view, BRect(area.right - kIndicatorWidth * unit,
		area.top, area.right, area.bottom), (flags & B_DISABLED) != 0
			? kDisabledOutline : kBlack, unit);
	view->PopState();
}


/*!	A pressed button goes dark, so its label goes white. */
void
PlatinumControlLook::DrawLabel(BView* view, const char* label,
	const rgb_color& base, uint32 flags, const BPoint& where,
	const rgb_color* textColor)
{
	if (textColor == NULL && (flags & B_ACTIVATED) != 0
		&& dynamic_cast<BButton*>(view) != NULL) {
		ForwardingControlLook::DrawLabel(view, label, base, flags, where, &kWhite);
		return;
	}
	ForwardingControlLook::DrawLabel(view, label, base, flags, where, textColor);
}


//	#pragma mark - menus


void
PlatinumControlLook::DrawMenuBarBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();
	view->SetHighColor(ui_color(B_PANEL_BACKGROUND_COLOR));
	view->FillRect(rect);

	// Tracker's item count uses this too, and shouldn't look like a menu bar
	if (view->Name() == NULL || strcmp(view->Name(), "CountVw") != 0) {
		view->SetHighColor(kWhite);
		view->FillRect(BRect(rect.left, rect.top, rect.right, rect.top));
		view->SetHighColor(kFieldShade);
		view->FillRect(BRect(rect.left, rect.bottom, rect.right, rect.bottom));
	}
	view->PopState();
}


void
PlatinumControlLook::DrawMenuFieldFrame(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base,
	const rgb_color& background, uint32 flags, uint32 borders)
{
	DrawButtonFrame(view, rect, updateRect, base, background,
		flags & ~B_DEFAULT_BUTTON, borders);
}


void
PlatinumControlLook::DrawMenuFieldBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, bool popupIndicator,
	uint32 flags)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	const bool disabled = (flags & B_DISABLED) != 0;
	// the bevels' lines a pixel wide at 100%
	const float unit = client_ui_unit();

	view->PushState();
	view->ClipToRect(rect);

	// the inner part of the field's frame, which the bar covers
	BRect frame;
	rgb_color background;
	uint32 frameFlags;
	if (menu_field_frame_in_bar(view, rect, flags, frame, background,
			frameFlags)) {
		DrawMenuFieldFrame(view, frame, updateRect, base, background,
			frameFlags);
		rect = frame;
	}

	view->SetHighColor(kFace);
	view->FillRect(rect);
	bevel(view, rect, disabled ? kFace : kWhite, disabled ? kFace : kShade,
		unit);

	if (popupIndicator) {
		// the arrows' own lavender box
		BRect indicator(rect);
		indicator.left = indicator.right - kIndicatorWidth * unit - 3 * unit;
		view->SetHighColor(disabled ? kDisabledOutline : kSoftOutline);
		view->FillRect(BRect(indicator.left, rect.top,
			indicator.left + unit - 1, rect.bottom));
		indicator.left += unit;
		view->SetHighColor(disabled ? kFace : kLavender);
		view->FillRect(indicator);
		if (!disabled)
			bevel(view, indicator, kLavenderLight, kLavenderShade, unit);
		draw_updown_arrows(view, indicator,
			disabled ? kDisabledOutline : kBlack, unit);
		rect.right = indicator.left - 2 * unit;
	}

	view->PopState();
}


void
PlatinumControlLook::DrawMenuFieldBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();
	view->ClipToRect(rect);
	view->SetHighColor(kFace);
	view->FillRect(rect);
	if ((flags & B_DISABLED) == 0)
		bevel(view, rect, kWhite, kShade);
	view->PopState();
}


void
PlatinumControlLook::DrawMenuBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();
	view->SetHighColor(base);
	view->FillRect(rect);

	view->SetHighColor(kBlack);
	if ((borders & B_LEFT_BORDER) != 0)
		view->FillRect(BRect(rect.left, rect.top, rect.left, rect.bottom));
	if ((borders & B_RIGHT_BORDER) != 0)
		view->FillRect(BRect(rect.right, rect.top, rect.right, rect.bottom));
	if ((borders & B_TOP_BORDER) != 0)
		view->FillRect(BRect(rect.left, rect.top, rect.right, rect.top));
	if ((borders & B_BOTTOM_BORDER) != 0)
		view->FillRect(BRect(rect.left, rect.bottom, rect.right, rect.bottom));
	view->PopState();

	if ((borders & B_LEFT_BORDER) != 0)
		rect.left++;
	if ((borders & B_RIGHT_BORDER) != 0)
		rect.right--;
	if ((borders & B_TOP_BORDER) != 0)
		rect.top++;
	if ((borders & B_BOTTOM_BORDER) != 0)
		rect.bottom--;
}


void
PlatinumControlLook::DrawMenuItemBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();
	view->SetHighColor((flags & (B_ACTIVATED | B_HOVER)) != 0
		&& (flags & B_DISABLED) == 0 ? kDeepBlue : base);
	view->FillRect(rect);
	view->PopState();
}


//	#pragma mark - status bars


void
PlatinumControlLook::DrawStatusBar(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, const rgb_color& barColor,
	float progressPosition)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();

	// its outline a pixel wide at 100%
	const float unit = client_ui_unit();
	view->SetHighColor(kBlack);
	stroke_rect(view, rect, unit);
	BRect inside = rect.InsetByCopy(unit, unit);
	view->SetHighColor(kGutter);
	view->FillRect(inside);

	if (progressPosition > rect.left + unit) {
		BRect bar(inside);
		bar.right = std::min(progressPosition - 1, inside.right);
		if (bar.IsValid()) {
			// dark at the edges and pale along a band in the middle
			const bool themed = barColor == ui_color(B_STATUS_BAR_COLOR);
			const rgb_color dark = themed ? kBarDark : mix(barColor, kBlack, 0.3f);
			const rgb_color light = themed ? kBarLight : mix(barColor, kWhite, 0.7f);
			BGradientLinear gradient;
			gradient.AddColor(dark, 0);
			gradient.AddColor(light, 128);
			gradient.AddColor(dark, 255);
			gradient.SetStart(bar.LeftTop());
			gradient.SetEnd(bar.LeftBottom());
			view->FillRect(bar, gradient);
		}
	}

	view->PopState();
}


//	#pragma mark - check boxes and radio buttons


void
PlatinumControlLook::DrawCheckBox(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	const bool disabled = (flags & B_DISABLED) != 0;
	const bool pressed = (flags & B_CLICKED) != 0;
	const rgb_color line = disabled ? kDisabledOutline : kBlack;

	view->PushState();

	// the lines a pixel wide at 100%
	const float unit = client_ui_unit();
	view->SetHighColor(line);
	stroke_rect(view, rect, unit);
	BRect inside = rect.InsetByCopy(unit, unit);
	view->SetHighColor(pressed ? kPressedLight : disabled ? kFace : kFace);
	view->FillRect(inside);
	if (!disabled && !pressed)
		bevel(view, inside, kWhite, kSoftShade, unit);

	view->SetHighColor(line);
	const float size = rect.Width() + 1;
	if ((flags & B_PARTIALLY_ACTIVATED) != 0) {
		// a square in the middle
		view->FillRect(rect.InsetByCopy(roundf(size / 4), roundf(size / 4)));
	} else if ((flags & B_ACTIVATED) != 0) {
		// a tick, two pixels thick, reaching a little past the box's top
		view->SetPenSize(2 * unit);
		view->SetFlags(view->Flags());
		const float left = rect.left + roundf(size * 0.22f);
		const float right = rect.right - roundf(size * 0.16f);
		const float low = rect.bottom - roundf(size * 0.24f);
		const float mid = left + roundf((right - left) * 0.34f);
		view->StrokeLine(BPoint(left, low - (mid - left)), BPoint(mid, low));
		view->StrokeLine(BPoint(mid, low), BPoint(right, low - (right - mid)));
	}

	view->PopState();
}


void
PlatinumControlLook::DrawRadioButton(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	const bool disabled = (flags & B_DISABLED) != 0;
	const bool pressed = (flags & B_CLICKED) != 0;
	const rgb_color line = disabled ? kDisabledOutline : kBlack;

	view->PushState();
	view->SetDrawingMode(B_OP_OVER);

	// a shaded ball
	BGradientLinear gradient;
	gradient.AddColor(pressed ? kPressedLight : kWhite, 0);
	gradient.AddColor(pressed ? kPressedFace : disabled ? kFace : kTrough, 255);
	gradient.SetStart(rect.LeftTop());
	gradient.SetEnd(rect.RightBottom());
	view->FillEllipse(rect, gradient);
	view->SetHighColor(line);
	// the outline a pixel wide at 100%
	for (int32 i = 0; i < (int32)client_ui_unit(); i++)
		view->StrokeEllipse(rect.InsetByCopy(i, i));

	if ((flags & B_ACTIVATED) != 0) {
		const float inset = roundf((rect.Width() + 1) * 0.3f);
		view->FillEllipse(rect.InsetByCopy(inset, inset));
	}

	view->PopState();
}


//	#pragma mark - scroll bars


void
PlatinumControlLook::DrawScrollBarBorder(BView* view, BRect rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();
	view->ClipToRect(rect);
	view->SetHighColor(kBlack);
	// as wide as the border BScrollBar leaves: the scale, rounded down
	const int32 width = (int32)floorf(std::max(1.0f, client_ui_scale())
		+ 0.001f);
	for (int32 i = 0; i < width; i++)
		view->StrokeRect(rect.InsetByCopy(i, i));
	view->PopState();
}


void
PlatinumControlLook::DrawScrollBarButton(BView* view, BRect rect,
	const BRect& updateRect, const rgb_color& base, const rgb_color& text,
	uint32 flags, int32 direction, orientation orientation, bool down)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	const bool disabled = (flags & B_DISABLED) != 0;

	view->PushState();
	view->ClipToRect(rect);

	// each of its pixels at 100% a block unit pixels square
	const float unit = client_ui_unit();
	view->SetHighColor(down ? kPressedFace : kFace);
	view->FillRect(rect);
	if (down)
		bevel(view, rect, kPressedLine, kPressedLight, unit);
	else if (!disabled)
		bevel(view, rect, kWhite, kGutter, unit);

	draw_arrow(view, rect, direction, disabled ? kTrough
		: down ? kWhite : kBlack, unit);

	view->PopState();
}


void
PlatinumControlLook::DrawScrollBarBackground(BView* view, BRect& rect1,
	BRect& rect2, const BRect& updateRect, const rgb_color& base, uint32 flags,
	orientation orientation)
{
	DrawScrollBarBackground(view, rect1, updateRect, base, flags, orientation);
	DrawScrollBarBackground(view, rect2, updateRect, base, flags, orientation);
}


void
PlatinumControlLook::DrawScrollBarBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();

	const bool disabled = (flags & B_DISABLED) != 0;
	view->SetHighColor(disabled ? kFace : kTrough);
	view->FillRect(rect);

	if (!disabled) {
		// sunk in, with its shadow along the side the light comes from, two
		// lines a pixel wide at 100%
		const PixelGrid g(rect, client_ui_unit());
		view->SetHighColor(kShade);
		if (orientation == B_VERTICAL)
			view->FillRect(BRect(g.Left(0), rect.top, g.LeftEnd(0), rect.bottom));
		else
			view->FillRect(BRect(rect.left, g.Top(0), rect.right, g.TopEnd(0)));
		view->SetHighColor(kTroughShade);
		if (orientation == B_VERTICAL) {
			view->FillRect(BRect(g.Left(1), rect.top, g.LeftEnd(1),
				rect.bottom));
		} else {
			view->FillRect(BRect(rect.left, g.Top(1), rect.right,
				g.TopEnd(1)));
		}
	}

	view->PopState();
}


void
PlatinumControlLook::DrawScrollBarThumb(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	orientation orientation, uint32 knobStyle)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();
	view->ClipToRect(rect);

	const bool disabled = (flags & B_DISABLED) != 0;
	const bool pressed = (flags & (B_ACTIVATED | B_HOVER)) != 0;

	// each of its pixels at 100% a block u pixels square
	const float u = client_ui_unit();
	view->SetHighColor(kBlack);
	stroke_rect(view, rect, u);
	BRect inside = rect.InsetByCopy(u, u);
	view->SetHighColor(disabled ? kFace : pressed ? kLavenderShade : kLavender);
	view->FillRect(inside);

	if (!disabled) {
		bevel(view, inside, kLavenderLight, kLavenderShade, u);

		// its grip, across the way it moves
		const int32 lines = 4;
		const float gap = 2 * u;
		if (orientation == B_VERTICAL) {
			const float middle = floorf((rect.top + rect.bottom + 1 - u) / 2);
			if (rect.Height() > lines * gap + 8 * u) {
				for (int32 i = 0; i < lines; i++) {
					const float y = middle - (lines - 1) * gap / 2 + i * gap;
					view->SetHighColor(kDeepBlue);
					view->FillRect(BRect(inside.left + 2 * u, y,
						inside.right - 2 * u, y + u - 1));
				}
			}
		} else {
			const float middle = floorf((rect.left + rect.right + 1 - u) / 2);
			if (rect.Width() > lines * gap + 8 * u) {
				for (int32 i = 0; i < lines; i++) {
					const float x = middle - (lines - 1) * gap / 2 + i * gap;
					view->SetHighColor(kDeepBlue);
					view->FillRect(BRect(x, inside.top + 2 * u, x + u - 1,
						inside.bottom - 2 * u));
				}
			}
		}
	}

	view->PopState();
}


//	#pragma mark - sliders


void
PlatinumControlLook::DrawSliderBar(BView* view, BRect rect,
	const BRect& updateRect, const rgb_color& base, rgb_color fillColor,
	uint32 flags, orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();

	// a sunk groove in the middle of what it's given, four pixels across
	// at 100%
	const float unit = client_ui_unit();
	BRect bar(rect);
	if (orientation == B_HORIZONTAL) {
		bar.top = floorf((rect.top + rect.bottom) / 2) + 1 - 2 * unit;
		bar.bottom = bar.top + 4 * unit - 1;
	} else {
		bar.left = floorf((rect.left + rect.right) / 2) + 1 - 2 * unit;
		bar.right = bar.left + 4 * unit - 1;
	}

	bevel(view, bar, kShade, kWhite, unit);
	view->SetHighColor(fillColor == base ? kTrough : fillColor);
	view->FillRect(bar.InsetByCopy(unit, unit));

	view->PopState();
}


/*!	A lavender pointer, its tip towards the slider's marks. */
void
PlatinumControlLook::DrawSliderThumb(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	const bool disabled = (flags & B_DISABLED) != 0;
	const rgb_color line = disabled ? kDisabledOutline : kBlack;
	const rgb_color face = disabled ? kFace
		: (flags & (B_HOVER | B_FOCUSED)) != 0 ? kLavenderLight : kLavender;

	view->PushState();

	// each of its pixels at 100% a block unit pixels square
	const float u = client_ui_unit();
	if (orientation == B_HORIZONTAL) {
		const float tip = std::min(floorf((rect.Width() + 1) / 2 / u), 4.0f);
		const float shoulder = rect.bottom - tip * u;
		view->SetHighColor(line);
		view->FillRect(BRect(rect.left, rect.top, rect.right, shoulder));
		for (int32 row = 1; row <= tip; row++) {
			view->FillRect(BRect(rect.left + row * u,
				shoulder + (row - 1) * u + 1, rect.right - row * u,
				shoulder + row * u));
		}
		view->SetHighColor(face);
		view->FillRect(BRect(rect.left + u, rect.top + u, rect.right - u,
			shoulder));
		for (int32 row = 1; row < tip; row++) {
			view->FillRect(BRect(rect.left + (row + 1) * u,
				shoulder + (row - 1) * u + 1, rect.right - (row + 1) * u,
				shoulder + row * u));
		}
		if (!disabled) {
			view->SetHighColor(kLavenderLight);
			view->FillRect(BRect(rect.left + u, rect.top + u, rect.right - u,
				rect.top + 2 * u - 1));
			view->FillRect(BRect(rect.left + u, rect.top + u,
				rect.left + 2 * u - 1, shoulder));
		}
	} else {
		const float tip = std::min(floorf((rect.Height() + 1) / 2 / u), 4.0f);
		const float shoulder = rect.right - tip * u;
		view->SetHighColor(line);
		view->FillRect(BRect(rect.left, rect.top, shoulder, rect.bottom));
		for (int32 column = 1; column <= tip; column++) {
			view->FillRect(BRect(shoulder + (column - 1) * u + 1,
				rect.top + column * u, shoulder + column * u,
				rect.bottom - column * u));
		}
		view->SetHighColor(face);
		view->FillRect(BRect(rect.left + u, rect.top + u, shoulder,
			rect.bottom - u));
		for (int32 column = 1; column < tip; column++) {
			view->FillRect(BRect(shoulder + (column - 1) * u + 1,
				rect.top + (column + 1) * u, shoulder + column * u,
				rect.bottom - (column + 1) * u));
		}
	}

	view->PopState();
}


//	#pragma mark - text controls


void
PlatinumControlLook::DrawTextControlBorder(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders)
{
	// two lines, each a pixel wide at 100%
	const float unit = client_ui_unit();
	if (!ShouldDraw(view, rect, updateRect)) {
		rect.InsetBy(2 * unit, 2 * unit);
		return;
	}

	view->PushState();

	// sunk in, and lavender when it has the focus
	if ((flags & B_FOCUSED) != 0) {
		view->SetHighColor(kLavenderShade);
		stroke_rect(view, rect, unit);
	} else
		bevel(view, rect, kFieldShade, kWhite, unit);
	view->SetHighColor((flags & B_DISABLED) != 0 ? kDisabledOutline : kBlack);
	stroke_rect(view, rect.InsetByCopy(unit, unit), unit);

	view->PopState();

	rect.InsetBy(2 * unit, 2 * unit);
}


//	#pragma mark - groups


/*!	An etched line: dark, with a pale one inside it. */
void
PlatinumControlLook::DrawGroupFrame(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 borders)
{
	if (borders != B_ALL_BORDERS) {
		ForwardingControlLook::DrawGroupFrame(view, rect, updateRect, base, borders);
		return;
	}

	view->PushState();
	view->SetHighColor(kFieldShade);
	view->StrokeRect(rect);
	view->SetHighColor(kEtch);
	view->StrokeRect(rect.InsetByCopy(1, 1));
	view->PopState();

	rect.InsetBy(3, 3);
}


//	#pragma mark - tabs


void
PlatinumControlLook::DrawTabFrame(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders, border_style borderStyle, uint32 side)
{
	if (side != BTabView::kTopSide) {
		TabSide turned(rect, side);
		if (turned.IsValid()) {
			DrawTabFrame(turned.View(), turned.Rect(), turned.Rect(),
				base, flags, borders, borderStyle, BTabView::kTopSide);
			turned.Draw(view, rect);
			turned.Inset(rect);
		}
		return;
	}
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();
	view->SetHighColor(base);
	view->FillRect(rect);

	if (borderStyle != B_NO_BORDER) {
		// a pixel high at 100%
		view->SetHighColor(kBlack);
		view->FillRect(BRect(rect.left, rect.bottom - client_ui_unit() + 1,
			rect.right, rect.bottom));
	}
	view->PopState();
}


/*!	A tab's shape, narrowing towards the top, its outline and the steps of
	its slope \a unit pixels across.
*/
static void
draw_tab(BView* view, const BRect& rect, float top, const rgb_color& fill,
	float unit)
{
	const float u = unit;
	const float slope = kTabSlope * u;
	const float height = rect.bottom - top;
	view->SetHighColor(kBlack);
	view->FillRect(BRect(rect.left + slope + u, top, rect.right - slope - u,
		top + u - 1));
	for (float y = top + u; y <= rect.bottom; y++) {
		const float inset = (kTabSlope
			- floorf((floorf((y - top) / u) * u) * kTabSlope / height)) * u;
		view->SetHighColor(kBlack);
		view->FillRect(BRect(rect.left + inset, y, rect.right - inset, y));
		view->SetHighColor(fill);
		view->FillRect(BRect(rect.left + inset + u, y, rect.right - inset - u,
			y));
	}
}


void
PlatinumControlLook::DrawActiveTab(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders, uint32 side, int32 index, int32 selected, int32 first,
	int32 last)
{
	if (side != BTabView::kTopSide) {
		TabSide turned(rect, side);
		if (turned.IsValid()) {
			DrawActiveTab(turned.View(), turned.Rect(), turned.Rect(),
				base, flags, borders, BTabView::kTopSide, index, selected,
				first, last);
			turned.Draw(view, rect);
			turned.Inset(rect);
		}
		return;
	}
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();
	view->ClipToRect(rect);
	view->SetHighColor(base);
	view->FillRect(rect);

	// joined to the page under it; its lines a pixel wide at 100%
	const float u = client_ui_unit();
	draw_tab(view, rect, rect.top, base, u);
	const float inner = rect.top + u;
	view->SetHighColor(kWhite);
	view->FillRect(BRect(rect.left + (kTabSlope + 1) * u, inner,
		rect.right - (kTabSlope + 1) * u, inner + u - 1));
	view->PopState();

	rect.left += 3 * u;
	rect.right -= 3 * u;
	rect.top += 3 * u;
	rect.bottom -= u;
}


void
PlatinumControlLook::DrawInactiveTab(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders, uint32 side, int32 index, int32 selected, int32 first,
	int32 last)
{
	if (side != BTabView::kTopSide) {
		TabSide turned(rect, side);
		if (turned.IsValid()) {
			DrawInactiveTab(turned.View(), turned.Rect(), turned.Rect(),
				base, flags, borders, BTabView::kTopSide, index, selected,
				first, last);
			turned.Draw(view, rect);
			turned.Inset(rect);
		}
		return;
	}
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();
	view->ClipToRect(rect);

	// a little lower than the active one, and behind the page's line
	const float u = client_ui_unit();
	view->SetHighColor(base);
	view->FillRect(rect);
	draw_tab(view, rect, rect.top + 2 * u, kInactiveTab, u);
	view->SetHighColor(kBlack);
	view->FillRect(BRect(rect.left, rect.bottom - u + 1, rect.right,
		rect.bottom));

	view->PopState();

	rect.left += 2 * u;
	rect.right -= 2 * u;
	rect.top += 4 * u;
	rect.bottom -= 2 * u;
}


}	// namespace BPrivate


extern "C" BControlLook*
instantiate_control_look(image_id id)
{
	return new (std::nothrow) BPrivate::PlatinumControlLook();
}
