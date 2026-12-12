/*
 * Copyright 2026, idumych.
 * Distributed under the terms of the MIT License.
 *
 * See NextControlLook.h. Colours and sizes were measured from the pictures of
 * Swizcore Studio's NeXT 2.0 (2004).
 */


#include "NextControlLook.h"

#include <algorithm>
#include <cmath>
#include <new>
#include <Bitmap.h>
#include <string.h>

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


/*!	A raised square's greys: its top and left edge, its face, the grey edge
	inside its bottom and right, and the black one outside that.
*/
struct Bevel {
	uint8	light;
	uint8	face;
	uint8	shade;
	uint8	edge;
};

static const Bevel kButton = { 0xff, 0xc0, 0x80, 0x00 };
static const Bevel kButtonDisabled = { 0xe0, 0xc0, 0xa0, 0x80 };
// the scroll bar's thumb and arrows, and the slider's knob
static const Bevel kScroller = { 0xf9, 0xc0, 0x5f, 0x00 };
static const Bevel kKnob = { 0xff, 0xbf, 0x7f, 0x00 };
static const Bevel kHeader = { 0xff, 0xc0, 0x80, 0x80 };

// check boxes: a white top and left, a face and a grey bottom and right, with
// their corners cut
static const uint8 kBoxLight = 0xff;
static const uint8 kBoxFace = 0xc6;
static const uint8 kBoxShade = 0x81;
static const uint8 kBoxDisabledFace = 0xc0;
static const uint8 kBoxDisabledShade = 0xa0;
static const uint8 kBoxDisabledMark = 0x80;

static const uint8 kRadioFace = 0xc5;

// stippled tracks: two greys in a checkerboard
static const pattern kStipple = { { 0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55, 0xaa,
	0x55 } };
static const rgb_color kTrackDark = GREY(0x80);
static const rgb_color kTrackLight = GREY(0xc7);
static const rgb_color kWellDark = GREY(0x7f);
static const rgb_color kWellLight = GREY(0xbd);
static const rgb_color kGrooveDark = GREY(0x81);
static const rgb_color kGrooveLight = GREY(0xc8);
static const rgb_color kScrollBorder = GREY(0x55);
static const rgb_color kArrowDisabled = GREY(0x80);

// a dimple in a scroll bar's thumb, a pit lit from the bottom right
static const uint8 kDimple[4][4] = {
	{ 0x6d, 0x1e, 0x0c, 0x4d },
	{ 0x19, 0x57, 0x92, 0x94 },
	{ 0x27, 0x9c, 0xce, 0xfb },
	{ 0x4c, 0xa1, 0xff, 0xf0 }
};

// text fields: sunk two deep
static const rgb_color kFieldOuterTop = GREY(0x55);
static const rgb_color kFieldInnerTop = GREY(0x00);
static const rgb_color kFieldOuterBottom = GREY(0xff);
static const rgb_color kFieldInnerBottom = GREY(0xaa);

static const rgb_color kGroupDark = GREY(0x80);
static const rgb_color kGroupLight = GREY(0xff);
static const rgb_color kMenuEdge = GREY(0x00);
static const rgb_color kMenuLight = GREY(0xff);

// a tab behind the chosen one: darker
static const uint8 kBackTabFace = 0xaa;

static const float kIndicatorWidth = 20;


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


static rgb_color
grey(uint8 level)
{
	rgb_color color = { level, level, level, 255 };
	return color;
}


static void
fill_line(BView* view, float left, float top, float right, float bottom,
	rgb_color color)
{
	if (left > right || top > bottom)
		return;
	view->SetHighColor(color);
	view->FillRect(BRect(left, top, right, bottom));
}


static void
fill_line(BView* view, float left, float top, float right, float bottom,
	uint8 level)
{
	fill_line(view, left, top, right, bottom, grey(level));
}


/*!	A checkerboard of two greys, its squares \a unit pixels across and lined
	up with the view's origin as the pattern's are.
*/
static void
fill_stipple(BView* view, const BRect& r, rgb_color dark, rgb_color light,
	float unit = 1)
{
	if (!r.IsValid())
		return;
	if (unit <= 1) {
		view->SetHighColor(dark);
		view->SetLowColor(light);
		view->FillRect(r, kStipple);
		return;
	}

	view->SetHighColor(light);
	view->FillRect(r);
	view->SetHighColor(dark);
	const int32 u = (int32)unit;
	const int32 firstColumn = (int32)floorf(r.left / u);
	const int32 lastColumn = (int32)floorf(r.right / u);
	const int32 firstRow = (int32)floorf(r.top / u);
	const int32 lastRow = (int32)floorf(r.bottom / u);
	for (int32 row = firstRow; row <= lastRow; row++) {
		// the pattern's dark squares are where column and row add up even
		int32 column = firstColumn + (((firstColumn + row) % 2) != 0 ? 1 : 0);
		for (; column <= lastColumn; column += 2) {
			view->FillRect(BRect(column * u, row * u, column * u + u - 1,
				row * u + u - 1) & r);
		}
	}
}


/*!	A raised square: a light top and left, the grey and black edges along its
	bottom and right, and its face. Its top right and bottom left corners belong
	to the black edge's row and column.
*/
static void
draw_raised(BView* view, BRect r, const Bevel& bevel, bool fill = true,
	float unit = 1)
{
	if (r.Width() < 2 * unit || r.Height() < 2 * unit)
		return;

	const PixelGrid g(r, unit);
	if (fill) {
		fill_line(view, g.Left(1), g.Top(1), g.Right(2), g.Bottom(2),
			bevel.face);
	}
	fill_line(view, g.Left(0), g.Top(0), g.Right(1), g.TopEnd(0), bevel.light);
	fill_line(view, g.Left(0), g.Top(1), g.LeftEnd(0), g.Bottom(1),
		bevel.light);
	fill_line(view, g.Left(1), g.BottomStart(1), g.Right(1), g.Bottom(1),
		bevel.shade);
	fill_line(view, g.RightStart(1), g.Top(1), g.Right(1), g.Bottom(1),
		bevel.shade);
	fill_line(view, g.Left(0), g.BottomStart(0), g.Right(0), g.Bottom(0),
		bevel.edge);
	fill_line(view, g.RightStart(0), g.Top(0), g.Right(0), g.Bottom(0),
		bevel.edge);
}


/*!	A pressed square: black along its top and left, and white elsewhere, as if
	lit from the other side.
*/
static void
draw_pressed(BView* view, BRect r, bool fill = true, float unit = 1)
{
	if (r.Width() < 2 * unit || r.Height() < 2 * unit)
		return;

	const PixelGrid g(r, unit);
	if (fill)
		fill_line(view, r.left, r.top, r.right, r.bottom, kWhite);
	else {
		fill_line(view, g.Left(0), g.BottomStart(0), g.Right(0), g.Bottom(0),
			kWhite);
		fill_line(view, g.RightStart(0), g.Top(0), g.Right(0), g.Bottom(0),
			kWhite);
	}
	fill_line(view, g.Left(0), g.Top(0), g.Right(1), g.TopEnd(0), kBlack);
	fill_line(view, g.Left(0), g.Top(0), g.LeftEnd(0), g.Bottom(1), kBlack);
}


static bool
is_pressed(uint32 flags)
{
	return (flags & (BControlLook::B_ACTIVATED
		| BControlLook::B_PARTIALLY_ACTIVATED | BControlLook::B_CLICKED)) != 0
		&& (flags & BControlLook::B_DISABLED) == 0;
}


//!	A button's bevel, raised or pressed, all of it or only its edges.
static void
draw_button(BView* view, BRect r, uint32 flags, bool fill = true,
	float unit = 1)
{
	if (is_pressed(flags))
		draw_pressed(view, r, fill, unit);
	else {
		draw_raised(view, r, (flags & BControlLook::B_DISABLED) != 0
			? kButtonDisabled : kButton, fill, unit);
	}
}


/*!	A small solid triangle, its point towards direction, half wide across and
	tall along.
*/
static void
draw_triangle(BView* view, const BRect& rect, int32 direction,
	const rgb_color& color, float half, float tall)
{
	const float x = floorf((rect.left + rect.right) / 2) + 0.5f;
	const float y = floorf((rect.top + rect.bottom) / 2) + 0.5f;
	const float base = tall / 2;
	BPoint points[3];
	switch (direction) {
		case BControlLook::B_UP_ARROW:
			points[0] = BPoint(x - half, y + base);
			points[1] = BPoint(x + half, y + base);
			points[2] = BPoint(x, y - base);
			break;
		case BControlLook::B_DOWN_ARROW:
			points[0] = BPoint(x - half, y - base);
			points[1] = BPoint(x + half, y - base);
			points[2] = BPoint(x, y + base);
			break;
		case BControlLook::B_LEFT_ARROW:
			points[0] = BPoint(x + base, y - half);
			points[1] = BPoint(x + base, y + half);
			points[2] = BPoint(x - base, y);
			break;
		default:
			points[0] = BPoint(x - base, y - half);
			points[1] = BPoint(x - base, y + half);
			points[2] = BPoint(x + base, y);
			break;
	}
	view->PushState();
	view->SetDrawingMode(B_OP_ALPHA);
	view->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
	view->SetHighColor(color);
	view->FillTriangle(points[0], points[1], points[2]);
	view->PopState();
}


//!	A dimple with its top left corner at x, y, its pixels unit pixels square.
static void
draw_dimple(BView* view, float x, float y, float unit = 1)
{
	for (int32 row = 0; row < 4; row++) {
		for (int32 column = 0; column < 4; column++) {
			fill_line(view, x + column * unit, y + row * unit,
				x + column * unit + unit - 1, y + row * unit + unit - 1,
				kDimple[row][column]);
		}
	}
}


/*!	A pop-up menu's mark: a small raised bar with a grey shadow two pixels
	down and to the right of it.
*/
static void
draw_popup_mark(BView* view, const BRect& area, bool disabled,
	float unit = 1)
{
	// each of its pixels at 100% a block unit pixels square
	const float u = unit;
	const float width = 9 * u;
	const float height = 6 * u;
	const float left = floorf((area.left + area.right - width - 2 * u) / 2)
		+ u;
	const float top = floorf((area.top + area.bottom - height - 2 * u) / 2);
	const BRect bar(left, top, left + width - 1, top + height - 1);
	const rgb_color shadow = disabled ? grey(0xa0) : grey(0x80);
	fill_line(view, bar.left + 2 * u, bar.bottom + 1, bar.right + 2 * u,
		bar.bottom + 2 * u, shadow);
	fill_line(view, bar.right + 1, bar.top + 2 * u, bar.right + 2 * u,
		bar.bottom + 2 * u, shadow);
	const Bevel bevel = disabled ? kButtonDisabled
		: Bevel{ 0xff, 0xc0, 0x7f, 0x00 };
	draw_raised(view, bar, bevel, true, u);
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


NextControlLook::NextControlLook()
{
}


NextControlLook::~NextControlLook()
{
}


//	#pragma mark - buttons


/*!	The whole bevel, so that its face fills the gap Haiku leaves inside the
	frame; the background draws the face again. A default button has a black
	line round it.
*/
void
NextControlLook::DrawButtonFrame(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base,
	const rgb_color& background, uint32 flags, uint32 borders)
{
	const bool isDefault = (flags & B_DEFAULT_BUTTON) != 0;
	// the bevel's lines, and the default button's, are a pixel wide at 100%
	const float unit = client_ui_unit();
	const float line = isDefault ? unit : 0;
	const float inset = 2 * unit + line;

	if (!ShouldDraw(view, rect, updateRect)) {
		rect.InsetBy(inset, inset);
		return;
	}

	view->PushState();
	view->ClipToRect(rect);

	BRect shape(rect);
	if (isDefault) {
		view->SetHighColor((flags & B_DISABLED) != 0 ? grey(0x80) : kBlack);
		for (int32 i = 0; i < (int32)line; i++) {
			view->StrokeRect(shape);
			shape.InsetBy(1, 1);
		}
	}
	draw_button(view, shape, flags, true, unit);

	view->PopState();

	rect.InsetBy(inset, inset);
}


void
NextControlLook::DrawButtonBackground(BView* view, BRect& rect,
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
		if ((flags & B_ACTIVATED) != 0)
			draw_pressed(view, rect);
		else
			draw_raised(view, rect, kHeader);
		view->PopState();
		return;
	}

	// the face inside the frame's edges
	fill_line(view, rect.left, rect.top, rect.right, rect.bottom,
		is_pressed(flags) ? grey(0xff)
			: grey((flags & B_DISABLED) != 0 ? kButtonDisabled.face
				: kButton.face));

	view->PopState();

	rect.InsetBy(1, 1);
}


void
NextControlLook::DrawButtonWithPopUpBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders, orientation orientation)
{
	BRect area(rect);
	DrawButtonBackground(view, rect, updateRect, base, flags, borders,
		orientation);

	// each pixel of the mark a block unit pixels square
	const float unit = client_ui_unit();
	view->PushState();
	view->ClipToRect(area);
	draw_popup_mark(view, BRect(area.right - 15 * unit, area.top,
		area.right - 2 * unit, area.bottom), (flags & B_DISABLED) != 0, unit);
	view->PopState();
}


//	#pragma mark - menus


//!	A grey bar, raised: white along its top and black along its bottom.
void
NextControlLook::DrawMenuBarBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();

	// Tracker's item count uses this too, and shouldn't look like a menu bar
	if (view->Name() != NULL && strcmp(view->Name(), "CountVw") == 0) {
		fill_line(view, rect.left, rect.top, rect.right, rect.bottom, base);
		view->PopState();
		return;
	}

	fill_line(view, rect.left, rect.top, rect.right, rect.bottom, base);
	fill_line(view, rect.left, rect.top, rect.right, rect.top, kMenuLight);
	if ((borders & B_BOTTOM_BORDER) != 0) {
		fill_line(view, rect.left, rect.bottom, rect.right, rect.bottom,
			kMenuEdge);
	}

	view->PopState();
}


/*!	A button's bevel. Haiku draws the field's background in its menu bar, a
	view two pixels inside this rectangle, so the edges have to be drawn here.
*/
void
NextControlLook::DrawMenuFieldFrame(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base,
	const rgb_color& background, uint32 flags, uint32 borders)
{
	// its edges two pixels deep at 100%
	const float unit = client_ui_unit();
	if (ShouldDraw(view, rect, updateRect)) {
		view->PushState();
		view->ClipToRect(rect);
		// an open menu leaves its field raised, as NeXTSTEP's did
		draw_button(view, rect, flags & ~(B_ACTIVATED | B_CLICKED), true,
			unit);
		view->PopState();
	}
	rect.InsetBy(2 * unit, 2 * unit);
}


//!	The button's face, with the pop-up mark at its right end.
void
NextControlLook::DrawMenuFieldBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, bool popupIndicator,
	uint32 flags)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	const bool disabled = (flags & B_DISABLED) != 0;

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

	// the face runs out under the frame's edges, which are drawn round it
	fill_line(view, rect.left, rect.top, rect.right, rect.bottom,
		disabled ? kButtonDisabled.face : kButton.face);

	if (popupIndicator) {
		const float unit = client_ui_unit();
		BRect indicator(rect);
		indicator.left = indicator.right - (kIndicatorWidth - 3) * unit;
		draw_popup_mark(view, indicator, disabled, unit);
		rect.right = indicator.left - unit;
	}

	view->PopState();
}


void
NextControlLook::DrawMenuFieldBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders)
{
	DrawMenuFieldBackground(view, rect, updateRect, base, false, flags);
}


//!	A grey menu with a black line round it, raised inside that.
void
NextControlLook::DrawMenuBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();
	fill_line(view, rect.left, rect.top, rect.right, rect.bottom, base);
	if ((borders & B_LEFT_BORDER) != 0)
		fill_line(view, rect.left, rect.top, rect.left, rect.bottom, kMenuEdge);
	if ((borders & B_RIGHT_BORDER) != 0)
		fill_line(view, rect.right, rect.top, rect.right, rect.bottom, kMenuEdge);
	if ((borders & B_TOP_BORDER) != 0)
		fill_line(view, rect.left, rect.top, rect.right, rect.top, kMenuEdge);
	if ((borders & B_BOTTOM_BORDER) != 0)
		fill_line(view, rect.left, rect.bottom, rect.right, rect.bottom, kMenuEdge);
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


/*!	A selected item is the menu selection colour, white in NeXT's theme, flat.
	The others are raised a little, a white line along their top and a grey one
	along their bottom, as NeXTSTEP's menu items were.
*/
void
NextControlLook::DrawMenuItemBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();
	const bool selected = (flags & (B_ACTIVATED | B_HOVER)) != 0
		&& (flags & B_DISABLED) == 0;
	fill_line(view, rect.left, rect.top, rect.right, rect.bottom,
		selected ? ui_color(B_MENU_SELECTED_BACKGROUND_COLOR) : base);
	view->PopState();
}


//	#pragma mark - status bars


/*!	A track stippled in two greys, sunk into the panel, and in it a bar in the
	status bar colour with a light line along its top and a grey one along its
	bottom.
*/
void
NextControlLook::DrawStatusBar(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, const rgb_color& barColor,
	float progressPosition)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();

	// its lines and the stipple's squares a pixel wide at 100%
	const float u = client_ui_unit();
	const PixelGrid g(rect, u);
	fill_line(view, g.Left(0), g.Top(0), g.Right(0), g.TopEnd(0), kBlack);
	fill_line(view, g.Left(0), g.Top(0), g.LeftEnd(0), g.Bottom(0), kBlack);
	fill_line(view, g.Left(1), g.BottomStart(0), g.Right(0), g.Bottom(0),
		kWhite);
	fill_line(view, g.RightStart(0), g.Top(1), g.Right(0), g.Bottom(0),
		kWhite);
	const BRect well(g.Left(1), g.Top(1), g.Right(1), g.Bottom(1));
	fill_stipple(view, well, kWellDark, kWellLight, u);

	if (progressPosition > well.left) {
		BRect bar(well);
		bar.right = std::min(progressPosition, well.right);
		fill_line(view, bar.left, bar.top, bar.right, bar.bottom, barColor);
		if (bar.Height() >= 4 * u) {
			fill_line(view, bar.left, bar.top, bar.right, bar.top + u - 1,
				mix(barColor, kWhite, 0.745f));
			fill_line(view, bar.left, bar.bottom - u + 1, bar.right,
				bar.bottom, mix(barColor, kWhite, 0.5f));
		}
	}

	view->PopState();
}


//	#pragma mark - check boxes and radio buttons


/*!	A square with its corners cut, white along its top and left and grey along
	its bottom and right. Its tick is black with a white line beside it, and
	pressed, the box is white with black along its top and left.
*/
void
NextControlLook::DrawCheckBox(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	const bool disabled = (flags & B_DISABLED) != 0;
	const bool down = (flags & B_CLICKED) != 0 && !disabled;

	view->PushState();

	BRect r(rect);
	r.bottom = r.top + r.Width();
	const float l = r.left, t = r.top, rr = r.right, b = r.bottom;
	const uint8 light = down ? 0x00 : kBoxLight;
	const uint8 face = down ? 0xff : disabled ? kBoxDisabledFace : kBoxFace;
	const uint8 shade = down ? 0xff : disabled ? kBoxDisabledShade : kBoxShade;
	// the edges a pixel wide at 100%
	const PixelGrid g(r, client_ui_unit());
	fill_line(view, g.Left(1), g.Top(1), g.Right(1), g.Bottom(1), face);
	fill_line(view, g.Left(1), g.Top(0), g.Right(1), g.TopEnd(0), light);
	fill_line(view, g.Left(0), g.Top(1), g.LeftEnd(0), g.Bottom(1), light);
	fill_line(view, g.Left(1), g.BottomStart(0), g.Right(1), g.Bottom(0),
		shade);
	fill_line(view, g.RightStart(0), g.Top(1), g.Right(0), g.Bottom(1), shade);

	// in a 14 pixel box, the tick's foot is three in from the left and three up
	// from the bottom, and its top three in from the right and the top
	const float size = r.Width() + 1;
	const float unit = size / 14;
	// the mark's lines a pixel wide at 100%
	const float px = g.Unit();
	const rgb_color mark = disabled ? grey(kBoxDisabledMark) : kBlack;
	if ((flags & B_PARTIALLY_ACTIVATED) != 0) {
		const float middle = floorf(t + size / 2) - px;
		fill_line(view, l + roundf(2 * unit), middle, rr - roundf(2 * unit),
			middle + px - 1, disabled ? face : 0xff);
		fill_line(view, l + roundf(2 * unit), middle + px,
			rr - roundf(2 * unit), middle + 2 * px - 1,
			disabled ? grey(kBoxDisabledMark) : grey(kBoxShade));
	} else if ((flags & B_ACTIVATED) != 0) {
		const BPoint foot(l + roundf(3 * unit), b - roundf(3 * unit));
		const BPoint top(rr - roundf(3 * unit), t + roundf(3 * unit));
		const BPoint stem(foot.x, t + roundf(6 * unit));
		if (px > 1)
			view->SetPenSize(px);
		// the white beside each stroke, then the black
		if (!disabled) {
			view->SetHighColor(kWhite);
			view->StrokeLine(foot + BPoint(-px, 0), top + BPoint(-px, 0));
			view->StrokeLine(stem + BPoint(-px, 0), foot + BPoint(-px, 0));
		}
		view->SetHighColor(mark);
		view->StrokeLine(foot, top);
		view->StrokeLine(stem, foot + BPoint(0, -px));
	}
	view->PopState();
}


/*!	A grey disc with a black rim round its top left half. When it's on, a white
	disc fills it; pressed, it is white.
*/
void
NextControlLook::DrawRadioButton(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	const bool disabled = (flags & B_DISABLED) != 0;
	const bool down = (flags & B_CLICKED) != 0 && !disabled;

	BRect ball(rect);
	ball.bottom = ball.top + ball.Width();

	view->PushState();
	view->SetDrawingMode(B_OP_ALPHA);
	view->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);

	view->SetHighColor(down ? kWhite : grey(disabled ? kBoxDisabledFace
		: kRadioFace));
	view->FillEllipse(ball);

	// the rim a pixel and a half wide at 100%
	const float unit = client_ui_unit();
	const float rim = 0.5f * unit;
	view->SetHighColor(disabled ? grey(0x80) : kBlack);
	view->SetPenSize(1.5f * unit);
	view->StrokeArc(ball.InsetByCopy(rim, rim), 45, 180);
	if (!disabled) {
		view->SetHighColor(kWhite);
		view->SetPenSize(unit);
		view->StrokeArc(ball.InsetByCopy(rim, rim), 225, 180);
	}

	if ((flags & B_ACTIVATED) != 0) {
		view->SetHighColor(disabled ? grey(0xe0) : kWhite);
		const float inset = roundf((ball.Width() + 1) * 0.15f);
		view->FillEllipse(ball.InsetByCopy(inset, inset));
	}
	view->PopState();
}


//	#pragma mark - scroll bars


void
NextControlLook::DrawScrollBarBorder(BView* view, BRect rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();
	view->ClipToRect(rect);
	view->SetHighColor(kScrollBorder);
	// as wide as the border BScrollBar leaves: the scale, rounded down
	const int32 width = (int32)floorf(std::max(1.0f, client_ui_scale())
		+ 0.001f);
	for (int32 i = 0; i < width; i++)
		view->StrokeRect(rect.InsetByCopy(i, i));
	view->PopState();
}


//!	A raised grey square with a black arrow; pressed, white with black.
void
NextControlLook::DrawScrollBarButton(BView* view, BRect rect,
	const BRect& updateRect, const rgb_color& base, const rgb_color& text,
	uint32 flags, int32 direction, orientation orientation, bool down)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	const bool disabled = (flags & B_DISABLED) != 0;

	view->PushState();
	view->ClipToRect(rect);

	// its edges a pixel wide at 100%, and the arrow 8 across and 7 deep
	const float unit = client_ui_unit();
	if (down && !disabled)
		draw_pressed(view, rect, true, unit);
	else
		draw_raised(view, rect, kScroller, true, unit);

	BRect glyph(rect);
	glyph.right -= unit;
	glyph.bottom -= unit;
	draw_triangle(view, glyph, direction, disabled ? kArrowDisabled : kBlack,
		4 * unit, 7 * unit);

	view->PopState();
}


void
NextControlLook::DrawScrollBarBackground(BView* view, BRect& rect1,
	BRect& rect2, const BRect& updateRect, const rgb_color& base, uint32 flags,
	orientation orientation)
{
	DrawScrollBarBackground(view, rect1, updateRect, base, flags, orientation);
	DrawScrollBarBackground(view, rect2, updateRect, base, flags, orientation);
}


//!	A track stippled in two greys.
void
NextControlLook::DrawScrollBarBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();
	fill_stipple(view, rect, kTrackDark, kTrackLight, client_ui_unit());
	view->PopState();
}


/*!	A raised grey thumb with two dimples across its middle. A bar with nothing
	to scroll has none.
*/
void
NextControlLook::DrawScrollBarThumb(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	orientation orientation, uint32 knobStyle)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();

	if ((flags & B_DISABLED) != 0) {
		BRect track(rect);
		DrawScrollBarBackground(view, track, updateRect, base, flags,
			orientation);
		view->PopState();
		return;
	}

	const BRect& t = rect;
	// each of its pixels at 100% a block u pixels square
	const float u = client_ui_unit();
	draw_raised(view, t, kScroller, true, u);

	// the dimples sit in the face, between the light edge and the two along
	// the bottom and right, three apart along the thumb
	const float across = orientation == B_VERTICAL
		? floorf((t.left + u + t.right - 2 * u - 3 * u) / 2)
		: floorf((t.top + u + t.bottom - 2 * u - 3 * u) / 2);
	const float along = orientation == B_VERTICAL ? t.Height() : t.Width();
	const float start = orientation == B_VERTICAL ? t.top : t.left;
	if (along >= 15 * u) {
		const bool two = along >= 20 * u;
		const float span = (two ? 11 : 4) * u;
		const float first = floorf(start + (along - u - span) / 2);
		for (int32 i = 0; i < (two ? 2 : 1); i++) {
			const float position = first + i * 7 * u;
			if (orientation == B_VERTICAL)
				draw_dimple(view, across, position, u);
			else
				draw_dimple(view, position, across, u);
		}
	}

	view->PopState();
}


float
NextControlLook::GetScrollBarWidth(orientation orientation)
{
	return roundf(15 * client_ui_scale());
}


//	#pragma mark - sliders


//!	A groove stippled in two greys, black along its top and left.
void
NextControlLook::DrawSliderBar(BView* view, BRect rect,
	const BRect& updateRect, const rgb_color& base, rgb_color fillColor,
	uint32 flags, orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();

	const bool disabled = (flags & B_DISABLED) != 0;
	const rgb_color dark = disabled ? grey(0x80) : kBlack;
	// its lines and dots a pixel wide at 100%
	const float unit = client_ui_unit();
	const PixelGrid g(rect, unit);
	fill_line(view, g.Left(0), g.Top(0), g.Right(0), g.TopEnd(0), dark);
	fill_line(view, g.Left(0), g.Top(0), g.LeftEnd(0), g.Bottom(0), dark);
	fill_line(view, g.Left(1), g.BottomStart(0), g.Right(0), g.Bottom(0),
		kWhite);
	fill_line(view, g.RightStart(0), g.Top(1), g.Right(0), g.Bottom(0),
		kWhite);
	const BRect inside(g.Left(1), g.Top(1), g.Right(1), g.Bottom(1));

	// an application's fill colour, when it has one; Haiku passes a grey tint
	// of the panel for the part with none
	const bool isGrey = fillColor.red == fillColor.green
		&& fillColor.green == fillColor.blue;
	if (!isGrey && !disabled) {
		view->SetHighColor(fillColor);
		view->FillRect(inside);
	} else {
		fill_stipple(view, inside, disabled ? grey(0xa0) : kGrooveDark,
			kGrooveLight, unit);
	}

	view->PopState();
}


//!	A square raised knob inside a black line; pressed, white with black.
void
NextControlLook::DrawSliderThumb(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	const bool disabled = (flags & B_DISABLED) != 0;

	view->PushState();
	// its lines a pixel wide at 100%
	const float unit = client_ui_unit();
	const rgb_color line = disabled ? grey(0x80) : kBlack;
	const PixelGrid o(rect, unit);
	fill_line(view, o.Left(0), o.Top(0), o.Right(0), o.TopEnd(0), line);
	fill_line(view, o.Left(0), o.BottomStart(0), o.Right(0), o.Bottom(0),
		line);
	fill_line(view, o.Left(0), o.Top(0), o.LeftEnd(0), o.Bottom(0), line);
	fill_line(view, o.RightStart(0), o.Top(0), o.Right(0), o.Bottom(0), line);
	const BRect knob(rect.InsetByCopy(unit, unit));
	if ((flags & B_ACTIVATED) != 0 && !disabled)
		draw_pressed(view, knob, true, unit);
	else {
		const Bevel bevel = disabled
			? Bevel{ 0xe0, 0xc0, 0xa0, 0xa0 } : kKnob;
		// the knob's grey edge is all its own: the black line round it is
		// already there
		const PixelGrid g(knob, unit);
		fill_line(view, knob.left, knob.top, knob.right, knob.bottom,
			bevel.face);
		fill_line(view, g.Left(0), g.Top(0), g.Right(1), g.TopEnd(0),
			bevel.light);
		fill_line(view, g.Left(0), g.Top(0), g.LeftEnd(0), g.Bottom(1),
			bevel.light);
		fill_line(view, g.Left(1), g.BottomStart(0), g.Right(0), g.Bottom(0),
			bevel.shade);
		fill_line(view, g.RightStart(0), g.Top(0), g.Right(0), g.Bottom(0),
			bevel.shade);
	}
	view->PopState();
}


//!	A pointer, grey with a black line round it, its tip towards the marks.
void
NextControlLook::DrawSliderTriangle(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, const rgb_color& fill,
	uint32 flags, orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	const bool disabled = (flags & B_DISABLED) != 0;

	view->PushState();
	view->SetDrawingMode(B_OP_ALPHA);
	view->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);

	// its sizes in pixels at 100%, times unit
	const float unit = client_ui_unit();
	BRect r(rect);
	r.bottom -= unit;
	BPoint points[5];
	if (orientation == B_HORIZONTAL) {
		const float tip = std::min(6.0f * unit, floorf(r.Width() / 2));
		points[0] = BPoint(r.left, r.top);
		points[1] = BPoint(r.right, r.top);
		points[2] = BPoint(r.right, r.bottom - tip);
		points[3] = BPoint((r.left + r.right) / 2, r.bottom);
		points[4] = BPoint(r.left, r.bottom - tip);
	} else {
		const float tip = std::min(6.0f * unit, floorf(r.Height() / 2));
		points[0] = BPoint(r.left, r.top);
		points[1] = BPoint(r.left, r.bottom);
		points[2] = BPoint(r.right - tip, r.bottom);
		points[3] = BPoint(r.right, (r.top + r.bottom) / 2);
		points[4] = BPoint(r.right - tip, r.top);
	}

	view->SetHighColor(grey((flags & B_ACTIVATED) != 0 && !disabled
		? 0xff : kKnob.face));
	view->FillPolygon(points, 5);
	view->SetHighColor(disabled ? grey(0x80) : kBlack);
	if (unit > 1)
		view->SetPenSize(unit);
	view->StrokePolygon(points, 5);

	view->PopState();
}


//	#pragma mark - text controls


/*!	Sunk into the panel two deep: dark grey and black lines along the top and
	left, white and light grey ones along the bottom and right. With the focus,
	the inner line is the keyboard navigation colour.
*/
void
NextControlLook::DrawTextControlBorder(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders)
{
	// each line a pixel wide at 100%
	const float unit = client_ui_unit();
	if (!ShouldDraw(view, rect, updateRect)) {
		rect.InsetBy(2 * unit, 2 * unit);
		return;
	}

	view->PushState();

	const bool disabled = (flags & B_DISABLED) != 0;
	const float lighter = disabled ? 0.5f : 0;
	const PixelGrid o(rect, unit);
	const PixelGrid i(rect.InsetByCopy(unit, unit), unit);
	const rgb_color outerTop = mix(kFieldOuterTop, base, lighter);
	const rgb_color outerBottom = mix(kFieldOuterBottom, base, lighter);
	fill_line(view, o.Left(0), o.Top(0), o.Right(0), o.TopEnd(0), outerTop);
	fill_line(view, o.Left(0), o.Top(0), o.LeftEnd(0), o.Bottom(0), outerTop);
	fill_line(view, o.Left(1), o.BottomStart(0), o.Right(0), o.Bottom(0),
		outerBottom);
	fill_line(view, o.RightStart(0), o.Top(1), o.Right(0), o.Bottom(0),
		outerBottom);

	rgb_color innerTop = mix(kFieldInnerTop, base, lighter);
	rgb_color innerBottom = mix(kFieldInnerBottom, base, lighter);
	if ((flags & B_FOCUSED) != 0 && !disabled) {
		innerTop = ui_color(B_KEYBOARD_NAVIGATION_COLOR);
		innerBottom = innerTop;
	}
	fill_line(view, i.Left(0), i.Top(0), i.Right(0), i.TopEnd(0), innerTop);
	fill_line(view, i.Left(0), i.Top(0), i.LeftEnd(0), i.Bottom(0), innerTop);
	fill_line(view, i.Left(1), i.BottomStart(0), i.Right(0), i.Bottom(0),
		innerBottom);
	fill_line(view, i.RightStart(0), i.Top(1), i.Right(0), i.Bottom(0),
		innerBottom);

	view->PopState();

	rect.InsetBy(2 * unit, 2 * unit);
}


//	#pragma mark - groups


//!	An etched line round the group: grey, with white beside it.
void
NextControlLook::DrawGroupFrame(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 borders)
{
	if (borders != B_ALL_BORDERS) {
		ForwardingControlLook::DrawGroupFrame(view, rect, updateRect, base, borders);
		return;
	}

	view->PushState();
	view->SetHighColor(kGroupLight);
	view->StrokeRect(BRect(rect.left + 1, rect.top + 1, rect.right,
		rect.bottom));
	view->SetHighColor(kGroupDark);
	view->StrokeRect(BRect(rect.left, rect.top, rect.right - 1,
		rect.bottom - 1));
	view->PopState();

	rect.InsetBy(2, 2);
}


//	#pragma mark - tabs


//!	The page's raised top edge, a white line that the tabs sit on.
void
NextControlLook::DrawTabFrame(BView* view, BRect& rect,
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
	fill_line(view, rect.left, rect.top, rect.right, rect.bottom, base);
	if (borderStyle != B_NO_BORDER) {
		// a pixel high at 100%
		fill_line(view, rect.left, rect.bottom - client_ui_unit() + 1,
			rect.right, rect.bottom, kWhite);
	}
	view->PopState();
}


//!	A tab, raised like a button but open at the bottom, a black edge on its right.
static void
draw_tab(BView* view, const BRect& r, uint8 face, float unit)
{
	// its edges a pixel wide at 100%
	const PixelGrid g(r, unit);
	fill_line(view, g.Left(1), g.Top(1), g.Right(2), r.bottom, face);
	fill_line(view, g.Left(1), g.Top(0), g.Right(2), g.TopEnd(0), kWhite);
	fill_line(view, g.Left(0), g.Top(1), g.LeftEnd(0), r.bottom, kWhite);
	fill_line(view, g.RightStart(1), g.Top(1), g.Right(1), r.bottom,
		grey(kButton.shade));
	fill_line(view, g.RightStart(0), g.Top(2), g.Right(0), r.bottom, kBlack);
	fill_line(view, g.RightStart(1), g.Top(0), g.Right(1), g.TopEnd(0),
		kBlack);
}


void
NextControlLook::DrawActiveTab(BView* view, BRect& rect,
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

	// a tab's edges a pixel wide at 100%
	const float unit = client_ui_unit();
	if (ShouldDraw(view, rect, updateRect)) {
		view->PushState();
		view->ClipToRect(rect);
		fill_line(view, rect.left, rect.top, rect.right, rect.bottom, base);
		draw_tab(view, rect, base.red, unit);
		// open to the page: the face goes down over the page's line
		fill_line(view, rect.left + unit, rect.bottom - unit + 1,
			rect.right - 2 * unit, rect.bottom, base);
		view->PopState();
	}

	rect.top += 3 * unit;
	rect.bottom -= unit;
	rect.left += 4 * unit;
	rect.right -= 4 * unit;
}


//!	A tab behind the chosen one is lower and darker, and sits on the line.
void
NextControlLook::DrawInactiveTab(BView* view, BRect& rect,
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

	// a tab's edges a pixel wide at 100%
	const float unit = client_ui_unit();
	if (ShouldDraw(view, rect, updateRect)) {
		view->PushState();
		view->ClipToRect(rect);
		fill_line(view, rect.left, rect.top, rect.right, rect.bottom, base);
		draw_tab(view, BRect(rect.left, rect.top + 2 * unit, rect.right,
			rect.bottom), kBackTabFace, unit);
		fill_line(view, rect.left, rect.bottom - unit + 1, rect.right,
			rect.bottom, kWhite);
		view->PopState();
	}

	rect.top += 3 * unit;
	rect.bottom -= unit;
	rect.left += 4 * unit;
	rect.right -= 4 * unit;
}


}	// namespace BPrivate


extern "C" BControlLook*
instantiate_control_look(image_id id)
{
	return new (std::nothrow) BPrivate::NextControlLook();
}
