/*
 * Copyright 2026, idumych.
 * Distributed under the terms of the GNU General Public License, version 3 or
 * later (see ../LICENSE).
 *
 * See AmigaControlLook.h. The colours, and how buttons, check boxes, radio
 * buttons, text fields and menus look, follow Arthur Choung's HOTDOG (its
 * objects/object-AmigaAlert.m, -AmigaChecklist.m, -AmigaRadio.m,
 * -AmigaTextFields.m and -AmigaMenu.m).
 */


#include "AmigaControlLook.h"

#include <algorithm>
#include <cmath>
#include <new>
#include <string.h>

#include <Button.h>
#include <InterfaceDefs.h>
#include <Menu.h>
#include <MenuField.h>
#include <Rect.h>
#include <TabView.h>
#include <View.h>

#include "UIScale.h"


namespace BPrivate {


#define GREY(level) { level, level, level, 255 }
#define RGB(hex) { (uint8)((hex) >> 16), (uint8)((hex) >> 8), (uint8)(hex), 255 }

// Workbench 1.3's colours, as HOTDOG gives them
static const rgb_color kBlack = RGB(0x000022);
static const rgb_color kWhite = GREY(0xff);
static const rgb_color kBlue = RGB(0x0055aa);
static const rgb_color kOrange = RGB(0xff8800);
// what a disabled control's lines and marks are drawn in
static const rgb_color kDisabled = RGB(0x7fa9d4);

static const float kIndicatorWidth = 19;


static void
fill_line(BView* view, float left, float top, float right, float bottom,
	rgb_color color)
{
	if (left > right || top > bottom)
		return;
	view->SetHighColor(color);
	view->FillRect(BRect(left, top, right, bottom));
}


static bool
is_pressed(uint32 flags)
{
	return (flags & (BControlLook::B_ACTIVATED
		| BControlLook::B_PARTIALLY_ACTIVATED | BControlLook::B_CLICKED)) != 0
		&& (flags & BControlLook::B_DISABLED) == 0;
}


static rgb_color
blue_line(uint32 flags)
{
	return (flags & BControlLook::B_DISABLED) != 0 ? kDisabled : kBlue;
}


// HOTDOG's check box and radio button pixels (objects/object-AmigaChecklist.m
// and -AmigaRadio.m), twelve by twelve: b is a pixel
static const char* const kCheckBox[] = {
	"bbbbbbbbbbbb", "b          b", "b          b", "b          b",
	"b          b", "b          b", "b          b", "b          b",
	"b          b", "b          b", "b          b", "bbbbbbbbbbbb"
};
static const char* const kCheckBoxOn[] = {
	"bbbbbbbbbbbb", "bb        bb", "b b      b b", "b  b    b  b",
	"b   b  b   b", "b    bb    b", "b    bb    b", "b   b  b   b",
	"b  b    b  b", "b b      b b", "bb        bb", "bbbbbbbbbbbb"
};
static const char* const kCheckBoxDown[] = {
	"bbbbbbbbbbbb", "bbbbbbbbbbbb", "bb        bb", "bb        bb",
	"bb        bb", "bb        bb", "bb        bb", "bb        bb",
	"bb        bb", "bb        bb", "bbbbbbbbbbbb", "bbbbbbbbbbbb"
};
static const char* const kRadio[] = {
	"    bbbb    ", "  bb    bb  ", " b        b ", " b        b ",
	"b          b", "b          b", "b          b", "b          b",
	" b        b ", " b        b ", "  bb    bb  ", "    bbbb    "
};
static const char* const kRadioOn[] = {
	"            ", "            ", "            ", "    bbbb    ",
	"   bbbbbb   ", "   bbbbbb   ", "   bbbbbb   ", "   bbbbbb   ",
	"    bbbb    ", "            ", "            ", "            "
};
static const char* const kRadioDown[] = {
	"    bbbb    ", "  bbbbbbbb  ", " bbb    bbb ", " bb      bb ",
	"bb        bb", "bb        bb", "bb        bb", "bb        bb",
	" bb      bb ", " bbb    bbb ", "  bbbbbbbb  ", "    bbbbb   "
};
static const int32 kMarkSize = 12;


//!	A rectangle's outline, \a width pixels wide, in the high colour.
static void
stroke_rect(BView* view, const BRect& rect, float width)
{
	for (int32 i = 0; i < (int32)width; i++)
		view->StrokeRect(rect.InsetByCopy(i, i));
}


/*!	Sets a pixel map's pixels, centred in rect, in one colour, each a block
	\a unit pixels square.
*/
static void
draw_pixels(BView* view, const BRect& rect, const char* const* rows,
	const rgb_color& color, float unit = 1)
{
	const float size = kMarkSize * unit;
	const float left = floorf((rect.left + rect.right + 1 - size) / 2);
	const float top = floorf((rect.top + rect.bottom + 1 - size) / 2);
	view->SetHighColor(color);
	for (int32 y = 0; y < kMarkSize; y++) {
		for (int32 x = 0; x < kMarkSize; x++) {
			if (rows[y][x] == 'b') {
				view->FillRect(BRect(left + x * unit, top + y * unit,
					left + x * unit + unit - 1, top + y * unit + unit - 1));
			}
		}
	}
}


/*!	A button as Workbench's: an orange outline, and a blue one inside it a
	pixel in at the sides and three at the top and bottom. Pressed, it is black.
	Each line is \a unit pixels wide, and the gaps as much bigger.
*/
static void
draw_button(BView* view, BRect r, uint32 flags, float unit = 1)
{
	const bool disabled = (flags & BControlLook::B_DISABLED) != 0;
	fill_line(view, r.left, r.top, r.right, r.bottom,
		is_pressed(flags) ? kBlack : kWhite);
	view->SetHighColor(disabled ? kDisabled : kOrange);
	stroke_rect(view, r, unit);
	const float inset = (r.Height() >= 14 * unit ? 3 : 2) * unit;
	view->SetHighColor(blue_line(flags));
	stroke_rect(view, BRect(r.left + unit, r.top + inset, r.right - unit,
		r.bottom - inset), unit);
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
		case BControlLook::B_LEFT_ARROW:
			points[0] = BPoint(x + base, y - half);
			points[1] = BPoint(x + base, y + half);
			points[2] = BPoint(x - base, y);
			break;
		case BControlLook::B_RIGHT_ARROW:
			points[0] = BPoint(x - base, y - half);
			points[1] = BPoint(x - base, y + half);
			points[2] = BPoint(x + base, y);
			break;
		default:
			points[0] = BPoint(x - half, y - base);
			points[1] = BPoint(x + half, y - base);
			points[2] = BPoint(x, y + base);
			break;
	}
	view->PushState();
	view->SetDrawingMode(B_OP_ALPHA);
	view->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
	view->SetHighColor(color);
	view->FillTriangle(points[0], points[1], points[2]);
	view->PopState();
}


/*!	A scroll arrow as System 7 drew it, pixel by pixel: an arrowhead on a stem,
	hollow, twelve pixels wide and ten tall, pointing up; the other directions
	are turned from it. Pressed, it is filled in. Each pixel is a whole number
	of pixels across at the user interface scale.
*/
static void
draw_scroll_arrow(BView* view, const BRect& rect, int32 direction,
	const rgb_color& color, bool filled)
{
	// each row's outline, and the columns filled inside it, pointing up
	static const char* const kRows[] = {
		".....##.....",
		"....#oo#....",
		"...#oooo#...",
		"..#oooooo#..",
		".#oooooooo#.",
		"####oooo####",
		"...#oooo#...",
		"...#oooo#...",
		"...#oooo#...",
		"...######..."
	};
	const int32 rows = sizeof(kRows) / sizeof(kRows[0]);
	const int32 columns = 12;
	const bool across = direction == BControlLook::B_LEFT_ARROW
		|| direction == BControlLook::B_RIGHT_ARROW;
	const float unit = std::max(1.0f, roundf(client_ui_scale()));
	const float width = (across ? rows : columns) * unit;
	const float height = (across ? columns : rows) * unit;
	const float left = floorf((rect.left + rect.right + 1 - width) / 2);
	const float top = floorf((rect.top + rect.bottom + 1 - height) / 2);

	view->PushState();
	view->SetHighColor(color);
	for (int32 row = 0; row < rows; row++) {
		for (int32 column = 0; column < columns; column++) {
			const char c = kRows[row][column];
			if (c == '.' || (c == 'o' && !filled))
				continue;
			float x, y;
			switch (direction) {
				case BControlLook::B_DOWN_ARROW:
					x = column; y = rows - 1 - row;
					break;
				case BControlLook::B_LEFT_ARROW:
					x = row; y = column;
					break;
				case BControlLook::B_RIGHT_ARROW:
					x = rows - 1 - row; y = column;
					break;
				default:
					x = column; y = row;
					break;
			}
			view->FillRect(BRect(left + x * unit, top + y * unit,
				left + x * unit + unit - 1, top + y * unit + unit - 1));
		}
	}
	view->PopState();
}


//	#pragma mark -


AmigaControlLook::AmigaControlLook()
{
}


AmigaControlLook::~AmigaControlLook()
{
}


//	#pragma mark - buttons


/*!	The whole button, so that its face fills the gap Haiku leaves inside the
	frame; the background draws the face again. A default button has a thick
	black ring round it, a pixel away, as System 7's had.
*/
void
AmigaControlLook::DrawButtonFrame(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base,
	const rgb_color& background, uint32 flags, uint32 borders)
{
	const bool isDefault = (flags & B_DEFAULT_BUTTON) != 0;
	// the outlines are a pixel wide at 100%
	const float unit = client_ui_unit();
	const float line = isDefault ? unit : 0;
	const float inset = 2 * unit + line;

	if (!ShouldDraw(view, rect, updateRect)) {
		rect.InsetBy(inset, inset);
		return;
	}

	view->PushState();
	view->ClipToRect(rect);
	fill_line(view, rect.left, rect.top, rect.right, rect.bottom, background);

	BRect shape(rect);
	if (isDefault) {
		// a second orange outline round the default button
		view->SetHighColor((flags & B_DISABLED) != 0 ? kDisabled : kOrange);
		for (int32 i = 0; i < (int32)line; i++) {
			view->StrokeRect(shape);
			shape.InsetBy(1, 1);
		}
	}
	draw_button(view, shape, flags, unit);

	view->PopState();

	rect.InsetBy(inset, inset);
}



void
AmigaControlLook::DrawButtonBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders, orientation orientation)
{
	// Tracker's column headers are drawn as a button's background; the view's
	// name is the only thing that tells them from any other button
	if (view->Name() != NULL && strcmp(view->Name(), "TitleView") == 0) {
		if (!ShouldDraw(view, rect, updateRect))
			return;
		view->PushState();
		const bool active = (flags & B_ACTIVATED) != 0;
		fill_line(view, rect.left, rect.top, rect.right, rect.bottom,
			active ? kBlue : kWhite);
		fill_line(view, rect.left, rect.bottom - client_ui_unit() + 1,
			rect.right, rect.bottom, kBlue);
		view->PopState();
		return;
	}

	// the Deskbar draws its items with this, in a menu: they get the menu's
	// white, which also clears what an item showed before
	if (dynamic_cast<BMenu*>(view) != NULL) {
		if (ShouldDraw(view, rect, updateRect)) {
			fill_line(view, rect.left, rect.top, rect.right, rect.bottom,
				(flags & B_ACTIVATED) != 0 ? kBlack : base);
		}
		return;
	}

	// the frame drew the face and both outlines, some of them in here
	rect.InsetBy(1, 1);
}



void
AmigaControlLook::DrawButtonWithPopUpBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders, orientation orientation)
{
	BRect area(rect);
	DrawButtonBackground(view, rect, updateRect, base, flags, borders,
		orientation);

	// the arrow's pixels a pixel square at 100%
	const float unit = client_ui_unit();
	view->PushState();
	view->ClipToRect(area);
	draw_triangle(view, BRect(area.right - 12 * unit, area.top,
		area.right - 2 * unit, area.bottom), B_DOWN_ARROW,
		is_pressed(flags) ? kOrange : blue_line(flags), 5 * unit, 5 * unit);
	view->PopState();
}


//!	A pressed button's label is white on its black face.
void
AmigaControlLook::DrawLabel(BView* view, const char* label,
	const BBitmap* icon, BRect rect, const BRect& updateRect,
	const rgb_color& base, uint32 flags, const BAlignment& alignment,
	const rgb_color* textColor)
{
	// BButton passes the control text colour; anything else is its own
	const rgb_color standard = ui_color(B_CONTROL_TEXT_COLOR);
	if ((textColor == NULL || (textColor->red == standard.red
			&& textColor->green == standard.green
			&& textColor->blue == standard.blue))
		&& is_pressed(flags) && dynamic_cast<BButton*>(view) != NULL) {
		ForwardingControlLook::DrawLabel(view, label, icon, rect, updateRect, base,
			flags, alignment, &kOrange);
		return;
	}
	ForwardingControlLook::DrawLabel(view, label, icon, rect, updateRect, base,
		flags, alignment, textColor);
}



//	#pragma mark - menus


//!	A white bar with a black line along its bottom.
void
AmigaControlLook::DrawMenuBarBackground(BView* view, BRect& rect,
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

	view->PopState();
}


/*!	How wide a scroll bar's border and the lines across it are, a pixel at
	100%: as wide as BScrollBar keeps its buttons and thumb in from its edge,
	the scale rounded down.
*/
static float
scroll_bar_line()
{
	return std::max(1.0f, floorf(client_ui_scale() + 0.001f));
}


/*!	A white box with a black outline and a shadow a pixel wide along its right
	and bottom. Haiku draws the field's background in its menu bar, a view two
	pixels inside this rectangle, so the edges are drawn here.
*/
void
AmigaControlLook::DrawMenuFieldFrame(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base,
	const rgb_color& background, uint32 flags, uint32 borders)
{
	// the outlines a pixel wide at 100%
	const float unit = client_ui_unit();
	if (ShouldDraw(view, rect, updateRect)) {
		view->PushState();
		view->ClipToRect(rect);
		fill_line(view, rect.left, rect.top, rect.right, rect.bottom,
			background);
		draw_button(view, rect, flags & ~(B_ACTIVATED | B_CLICKED), unit);
		view->PopState();
	}
	rect.InsetBy(2 * unit, 2 * unit);
}



//!	The box's white inside, with a black triangle pointing down at its right.
void
AmigaControlLook::DrawMenuFieldBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, bool popupIndicator,
	uint32 flags)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();
	view->ClipToRect(rect);

	// redraws the field inside its menu bar, which Haiku clears first and
	// places 2 pixels inside it (Renku scales that, to whole pixels); the
	// outlines a pixel wide at 100%, so at the scale they may reach further
	// in
	const float unit = client_ui_unit();
	const float margin = dynamic_cast<BMenuField*>(view->Parent()) != NULL
		? view->Frame().top : 2;
	draw_button(view, rect.InsetByCopy(-margin, -margin),
		flags & ~(B_ACTIVATED | B_CLICKED), unit);
	rect.InsetBy(2 * unit - margin, 2 * unit - margin);

	if (popupIndicator) {
		BRect indicator(rect);
		indicator.left = indicator.right - (kIndicatorWidth - 3) * unit;
		draw_triangle(view, indicator, B_DOWN_ARROW, blue_line(flags),
			5 * unit, 5 * unit);
		rect.right = indicator.left - unit;
	}

	view->PopState();
}



void
AmigaControlLook::DrawMenuFieldBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders)
{
	DrawMenuFieldBackground(view, rect, updateRect, base, false, flags);
}


//!	A white menu with a black line round it.
void
AmigaControlLook::DrawMenuBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	// the line a pixel wide at 100%
	const float u = client_ui_unit();
	view->PushState();
	fill_line(view, rect.left, rect.top, rect.right, rect.bottom, base);
	if ((borders & B_LEFT_BORDER) != 0)
		fill_line(view, rect.left, rect.top, rect.left + u - 1, rect.bottom, kBlue);
	if ((borders & B_RIGHT_BORDER) != 0) {
		fill_line(view, rect.right - u + 1, rect.top, rect.right, rect.bottom,
			kBlue);
	}
	if ((borders & B_TOP_BORDER) != 0)
		fill_line(view, rect.left, rect.top, rect.right, rect.top + u - 1, kBlue);
	if ((borders & B_BOTTOM_BORDER) != 0) {
		fill_line(view, rect.left, rect.bottom - u + 1, rect.right, rect.bottom,
			kBlue);
	}
	view->PopState();

	if ((borders & B_LEFT_BORDER) != 0)
		rect.left += u;
	if ((borders & B_RIGHT_BORDER) != 0)
		rect.right -= u;
	if ((borders & B_TOP_BORDER) != 0)
		rect.top += u;
	if ((borders & B_BOTTOM_BORDER) != 0)
		rect.bottom -= u;
}


//!	A selected item is the menu selection colour, black in System 7, flat.
void
AmigaControlLook::DrawMenuItemBackground(BView* view, BRect& rect,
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


//!	A black outline round a white track, and in it a bar in the status bar colour.
void
AmigaControlLook::DrawStatusBar(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, const rgb_color& barColor,
	float progressPosition)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	// the outline and the margin inside it a pixel wide at 100%
	const float u = client_ui_unit();
	view->PushState();
	view->SetHighColor(kBlue);
	stroke_rect(view, rect, u);
	const BRect well(rect.InsetByCopy(u, u));
	fill_line(view, well.left, well.top, well.right, well.bottom, kWhite);
	if (progressPosition > well.left) {
		fill_line(view, well.left + u, well.top + u,
			std::min(progressPosition, well.right - u), well.bottom - u,
			barColor);
	}
	view->PopState();
}



//	#pragma mark - check boxes and radio buttons


/*!	A white square with a black outline, and a cross from corner to corner when
	it's on. Held down, the outline is drawn twice.
*/
void
AmigaControlLook::DrawCheckBox(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	const bool disabled = (flags & B_DISABLED) != 0;
	const bool down = (flags & B_CLICKED) != 0 && !disabled;
	const rgb_color color = disabled ? kDisabled : down ? kOrange : kBlue;

	// each pixel of the box a block of whole pixels
	const float unit = client_ui_unit();
	view->PushState();
	BRect r(rect);
	r.bottom = r.top + r.Width();
	if ((flags & B_ACTIVATED) != 0)
		draw_pixels(view, r, kCheckBoxOn, color, unit);
	else
		draw_pixels(view, r, down ? kCheckBoxDown : kCheckBox, color, unit);
	if ((flags & B_PARTIALLY_ACTIVATED) != 0) {
		const float size = kMarkSize * unit;
		const float left = floorf((r.left + r.right + 1 - size) / 2);
		const float top = floorf((r.top + r.bottom + 1 - size) / 2);
		fill_line(view, left + 3 * unit, top + 5 * unit,
			left + (kMarkSize - 3) * unit - 1, top + 7 * unit - 1, color);
	}
	view->PopState();
}



/*!	A white circle with a black outline, and a black dot in it when it's on.
	Held down, the outline is drawn twice.
*/
void
AmigaControlLook::DrawRadioButton(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	const bool disabled = (flags & B_DISABLED) != 0;
	const bool down = (flags & B_CLICKED) != 0 && !disabled;
	const rgb_color color = disabled ? kDisabled : down ? kOrange : kBlue;

	// each pixel of the ring a block of whole pixels
	const float unit = client_ui_unit();
	view->PushState();
	BRect ball(rect);
	ball.bottom = ball.top + ball.Width();
	draw_pixels(view, ball, down ? kRadioDown : kRadio, color, unit);
	if ((flags & B_ACTIVATED) != 0)
		draw_pixels(view, ball, kRadioOn, color, unit);
	view->PopState();
}



//	#pragma mark - scroll bars


void
AmigaControlLook::DrawScrollBarBorder(BView* view, BRect rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();
	view->ClipToRect(rect);
	view->SetHighColor(kBlue);
	stroke_rect(view, rect, scroll_bar_line());
	view->PopState();
}



/*!	A light box with a hollow arrow, in black, or grey when there is nothing to
	scroll; held down, the arrow is filled in. A black line parts it from the
	track.
*/
void
AmigaControlLook::DrawScrollBarButton(BView* view, BRect rect,
	const BRect& updateRect, const rgb_color& base, const rgb_color& text,
	uint32 flags, int32 direction, orientation orientation, bool down)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	const bool disabled = (flags & B_DISABLED) != 0;

	view->PushState();
	view->ClipToRect(rect);

	fill_line(view, rect.left, rect.top, rect.right, rect.bottom,
		down && !disabled ? kBlack : kWhite);
	// the line a pixel wide at 100%, as wide as BScrollBar's border
	const float line = scroll_bar_line();
	switch (direction) {
		case B_UP_ARROW:
			fill_line(view, rect.left, rect.bottom - line + 1, rect.right,
				rect.bottom, kBlue);
			rect.bottom -= line;
			break;
		case B_DOWN_ARROW:
			fill_line(view, rect.left, rect.top, rect.right,
				rect.top + line - 1, kBlue);
			rect.top += line;
			break;
		case B_LEFT_ARROW:
			fill_line(view, rect.right - line + 1, rect.top, rect.right,
				rect.bottom, kBlue);
			rect.right -= line;
			break;
		case B_RIGHT_ARROW:
			fill_line(view, rect.left, rect.top, rect.left + line - 1,
				rect.bottom, kBlue);
			rect.left += line;
			break;
	}
	draw_scroll_arrow(view, rect, direction,
		disabled ? kDisabled : down ? kOrange : kBlue, down && !disabled);

	view->PopState();
}


void
AmigaControlLook::DrawScrollBarBackground(BView* view, BRect& rect1,
	BRect& rect2, const BRect& updateRect, const rgb_color& base, uint32 flags,
	orientation orientation)
{
	DrawScrollBarBackground(view, rect1, updateRect, base, flags, orientation);
	DrawScrollBarBackground(view, rect2, updateRect, base, flags, orientation);
}


/*!	A track stippled in grey, or light and plain when there is nothing to
	scroll.
*/
void
AmigaControlLook::DrawScrollBarBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();
	fill_line(view, rect.left, rect.top, rect.right, rect.bottom, kWhite);
	view->PopState();
}



/*!	A box in the window colour with a black outline, lit inside along its top
	and left and shaded along its bottom and right. A bar with nothing to scroll
	has none.
*/
void
AmigaControlLook::DrawScrollBarThumb(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	orientation orientation, uint32 knobStyle)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();
	BRect track(rect);
	DrawScrollBarBackground(view, track, updateRect, base, flags, orientation);
	if ((flags & B_DISABLED) == 0) {
		// a blue knob, a white margin round it inside the track, 2 pixels
		// at 100%
		const float u = client_ui_unit();
		BRect knob(rect.InsetByCopy(2 * u, 2 * u));
		if (knob.IsValid())
			fill_line(view, knob.left, knob.top, knob.right, knob.bottom, kBlue);
	}
	view->PopState();
}



float
AmigaControlLook::GetScrollBarWidth(orientation orientation)
{
	return roundf(15 * client_ui_scale());
}


//	#pragma mark - sliders


//!	A thin white groove with a black outline, in the middle of what it's given.
void
AmigaControlLook::DrawSliderBar(BView* view, BRect rect,
	const BRect& updateRect, const rgb_color& base, rgb_color fillColor,
	uint32 flags, orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();

	// five pixels across at 100%, the outline one
	const float unit = client_ui_unit();
	BRect bar(rect);
	if (orientation == B_HORIZONTAL) {
		bar.top = floorf((rect.top + rect.bottom) / 2) - 2 * unit;
		bar.bottom = bar.top + 5 * unit - 1;
	} else {
		bar.left = floorf((rect.left + rect.right) / 2) - 2 * unit;
		bar.right = bar.left + 5 * unit - 1;
	}
	view->SetHighColor(blue_line(flags));
	stroke_rect(view, bar, unit);
	// an application's fill colour, when it has one; Haiku passes a grey tint
	// of the panel for the part with none
	const bool isGrey = fillColor.red == fillColor.green
		&& fillColor.green == fillColor.blue;
	const BRect inside(bar.InsetByCopy(unit, unit));
	fill_line(view, inside.left, inside.top, inside.right, inside.bottom,
		!isGrey && (flags & B_DISABLED) == 0 ? fillColor : kWhite);

	view->PopState();
}



//!	A white knob with a black outline and a line across its middle.
void
AmigaControlLook::DrawSliderThumb(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();
	const bool down = (flags & B_ACTIVATED) != 0;
	fill_line(view, rect.left, rect.top, rect.right, rect.bottom,
		down ? kOrange : blue_line(flags));
	// the line two pixels in, a pixel wide at 100%
	const float unit = client_ui_unit();
	view->SetHighColor(kWhite);
	stroke_rect(view, rect.InsetByCopy(2 * unit, 2 * unit), unit);
	view->PopState();
}



//!	A white pointer with a black outline, its tip towards the marks.
void
AmigaControlLook::DrawSliderTriangle(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, const rgb_color& fill,
	uint32 flags, orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();
	view->SetDrawingMode(B_OP_ALPHA);
	view->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);

	// the outline a pixel wide at 100%
	const float unit = client_ui_unit();
	view->SetPenSize(unit);
	BRect r(rect);
	r.bottom -= unit;
	// the pen is centred on the outline: keep all of it inside rect
	const float inset = (unit - 1) / 2;
	r.InsetBy(inset, inset);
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
	view->SetHighColor((flags & B_ACTIVATED) != 0 ? kOrange : kWhite);
	view->FillPolygon(points, 5);
	view->SetHighColor(blue_line(flags));
	view->StrokePolygon(points, 5);
	view->PopState();
}


//	#pragma mark - text controls


/*!	A black outline round the white field, with a grey line inside it; with the
	focus, that line is the keyboard navigation colour.
*/
void
AmigaControlLook::DrawTextControlBorder(BView* view, BRect& rect,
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
	const bool disabled = (flags & B_DISABLED) != 0;
	view->SetHighColor(disabled ? kDisabled : kBlue);
	stroke_rect(view, rect, unit);
	view->SetHighColor((flags & B_FOCUSED) != 0 && !disabled ? kOrange
		: ui_color(B_PANEL_BACKGROUND_COLOR));
	stroke_rect(view, rect.InsetByCopy(unit, unit), unit);
	view->PopState();

	rect.InsetBy(2 * unit, 2 * unit);
}



//	#pragma mark - groups


//!	An etched line round the group: grey, with white beside it.
void
AmigaControlLook::DrawGroupFrame(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 borders)
{
	if (borders != B_ALL_BORDERS) {
		ForwardingControlLook::DrawGroupFrame(view, rect, updateRect, base, borders);
		return;
	}

	// the line and the gap inside it a pixel wide at 100%
	const float u = client_ui_unit();
	view->PushState();
	view->SetHighColor(kBlue);
	stroke_rect(view, rect, u);
	view->PopState();

	rect.InsetBy(2 * u, 2 * u);
}



//	#pragma mark - tabs


/*!	The page's edge on the tabs' side, as the rectangle's rows or columns, a
	pixel at 100%.
*/
static BRect
page_edge(const BRect& r, uint32 side)
{
	const float u = client_ui_unit();
	switch (side) {
		case BTabView::kBottomSide:
			return BRect(r.left, r.top, r.right, r.top + u - 1);
		case BTabView::kLeftSide:
			return BRect(r.right - u + 1, r.top, r.right, r.bottom);
		case BTabView::kRightSide:
			return BRect(r.left, r.top, r.left + u - 1, r.bottom);
		default:
			return BRect(r.left, r.bottom - u + 1, r.right, r.bottom);
	}
}


/*!	A tab: a black outline round its face, with its corners rounded away from
	the page and open towards it. One behind the chosen tab is pushed two pixels
	back from the page, and sits on its line. These are pixels at 100%.
*/
static void
draw_tab(BView* view, const BRect& rect, uint32 side, const rgb_color& face,
	bool open)
{
	const float u = client_ui_unit();
	BRect r(rect);
	BRect shape(rect);
	const float back = open ? 0 : 2 * u;
	switch (side) {
		case BTabView::kBottomSide:
			r.bottom -= back;
			shape = BRect(r.left, r.top - 4 * u, r.right, r.bottom);
			break;
		case BTabView::kLeftSide:
			r.left += back;
			shape = BRect(r.left, r.top, r.right + 4 * u, r.bottom);
			break;
		case BTabView::kRightSide:
			r.right -= back;
			shape = BRect(r.left - 4 * u, r.top, r.right, r.bottom);
			break;
		default:
			r.top += back;
			shape = BRect(r.left, r.top, r.right, r.bottom + 4 * u);
			break;
	}

	view->PushState();
	view->ClipToRect(rect);
	view->SetDrawingMode(B_OP_ALPHA);
	view->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
	view->SetHighColor(kBlue);
	view->FillRect(shape);
	view->SetHighColor(face);
	view->FillRect(shape.InsetByCopy(u, u));
	view->PopState();

	if (!open) {
		const BRect edge = page_edge(rect, side);
		fill_line(view, edge.left, edge.top, edge.right, edge.bottom, kBlue);
	}
}


//!	Where a tab's label goes: inside its outline, a little away from the page.
static void
inset_tab(BRect& rect, uint32 side)
{
	const float u = client_ui_unit();
	switch (side) {
		case BTabView::kBottomSide:
			rect.top += u;
			rect.bottom -= 3 * u;
			rect.left += 4 * u;
			rect.right -= 4 * u;
			break;
		case BTabView::kLeftSide:
			rect.left += 3 * u;
			rect.right -= u;
			rect.top += 4 * u;
			rect.bottom -= 4 * u;
			break;
		case BTabView::kRightSide:
			rect.left += u;
			rect.right -= 3 * u;
			rect.top += 4 * u;
			rect.bottom -= 4 * u;
			break;
		default:
			rect.top += 3 * u;
			rect.bottom -= u;
			rect.left += 4 * u;
			rect.right -= 4 * u;
			break;
	}
}


//!	A black line along the page's edge that the tabs sit on.
void
AmigaControlLook::DrawTabFrame(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders, border_style borderStyle, uint32 side)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();
	fill_line(view, rect.left, rect.top, rect.right, rect.bottom, base);
	if (borderStyle != B_NO_BORDER) {
		const BRect edge = page_edge(rect, side);
		fill_line(view, edge.left, edge.top, edge.right, edge.bottom, kBlue);
	}
	view->PopState();
}


void
AmigaControlLook::DrawActiveTab(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders, uint32 side, int32 index, int32 selected, int32 first,
	int32 last)
{
	if (ShouldDraw(view, rect, updateRect)) {
		view->PushState();
		view->ClipToRect(rect);
		fill_line(view, rect.left, rect.top, rect.right, rect.bottom, base);
		draw_tab(view, rect, side, base, true);
		view->PopState();
	}

	inset_tab(rect, side);
}


void
AmigaControlLook::DrawInactiveTab(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders, uint32 side, int32 index, int32 selected, int32 first,
	int32 last)
{
	if (ShouldDraw(view, rect, updateRect)) {
		view->PushState();
		view->ClipToRect(rect);
		fill_line(view, rect.left, rect.top, rect.right, rect.bottom, base);
		draw_tab(view, rect, side, kWhite, false);
		view->PopState();
	}

	inset_tab(rect, side);
}


}	// namespace BPrivate


extern "C" BControlLook*
instantiate_control_look(image_id id)
{
	return new (std::nothrow) BPrivate::AmigaControlLook();
}
