/*
 * Copyright 2026, idumych.
 * Copyright 2026, Gonx contributors.
 * Distributed under the terms of the MIT License.
 *
 * Control look in the style of BeOS R5.1 "Dano". Colours and shapes were
 * measured from screenshots of a running system; see DanoControlLook.h. Those
 * were 16 bits per pixel, so white read as #F8FCF8 and is taken to be #FFFFFF.
 */


#include "DanoControlLook.h"

#include <algorithm>
#include <string.h>
#include <cmath>
#include <new>

#include <Bitmap.h>
#include <Button.h>
#include <Control.h>
#include <InterfaceDefs.h>
#include <MenuBar.h>
#include <MenuField.h>
#include <MenuItem.h>

#include "MenuMargins.h"
#include "UIScale.h"
#include <Rect.h>
#include <TabView.h>
#include <View.h>


namespace BPrivate {


static const rgb_color kBlack = { 0, 0, 0, 255 };
static const rgb_color kWhite = { 255, 255, 255, 255 };

// buttons, check boxes and radio buttons
static const rgb_color kFace = { 240, 244, 240, 255 };
static const rgb_color kDisabledFace = { 224, 222, 224, 255 };
static const rgb_color kPressedFace = { 228, 228, 228, 255 };
static const rgb_color kDisabledLine = { 160, 156, 160, 255 };
static const rgb_color kCorner = { 184, 184, 184, 255 };
static const rgb_color kShadowNear = { 152, 152, 152, 255 };
static const rgb_color kShadowFar = { 184, 184, 184, 255 };
static const rgb_color kPressedLabel = { 112, 112, 112, 255 };

// the blue of default buttons, arrow tabs and marks, and its shades
static const rgb_color kAccent = { 116, 120, 188, 255 };
static const rgb_color kAccentNear = { 80, 84, 128, 255 };
static const rgb_color kAccentFar = { 96, 100, 160, 255 };

// text fields
static const rgb_color kFieldInner = { 176, 180, 176, 255 };

// slider grooves, scroll bars, frames and tabs
static const rgb_color kGroove = { 152, 152, 152, 255 };
static const rgb_color kGrooveEdge = { 112, 112, 112, 255 };
static const rgb_color kGrooveInner = { 128, 128, 128, 255 };
static const rgb_color kThumb = { 232, 236, 232, 255 };
static const rgb_color kTrough = { 200, 200, 200, 255 };
static const rgb_color kTroughEdge = { 184, 184, 184, 255 };
static const rgb_color kThumbEnd = { 96, 96, 96, 255 };
static const rgb_color kButtonEdge = { 192, 192, 192, 255 };
static const rgb_color kArrow = { 120, 120, 120, 255 };
static const rgb_color kArrowFill = { 232, 232, 232, 255 };
static const rgb_color kFrameOuter = { 184, 184, 184, 255 };
static const rgb_color kFrameInner = { 152, 152, 152, 255 };
static const rgb_color kTabDark = { 96, 96, 96, 255 };
static const rgb_color kGroup = { 160, 164, 160, 255 };

// status bars' empty end
static const rgb_color kStatusEmpty = { 152, 156, 152, 255 };
static const rgb_color kStatusEdge = { 104, 108, 104, 255 };
static const rgb_color kStatusInner = { 128, 132, 128, 255 };


// Marks, traced as pixels, so they keep their deliberate overflow and shading.
// The letters are colours; a space leaves what is there, and D is the control's
// background. They scale by whole pixels for larger fonts.
static const char* const kCheckOff[] = {
	" ########    ",
	"#cccccccc#   ",
	"#cccccccc#g  ",
	"#cccccccc#gh ",
	"#cccccccc#gh ",
	"#cccccccc#gh ",
	"#cccccccc#gh ",
	"#cccccccc#gh ",
	"#cccccccc#gh ",
	" ########ggh ",
	"  gggggggghh ",
	"   hhhhhhhh  ",
};
static const int32 kCheckOffRows = sizeof(kCheckOff) / sizeof(kCheckOff[0]);

// five rows above the box, and three columns left of it
static const char* const kCheckOn[] = {
	"           ##     ",
	"          #aa#    ",
	"         #aaa#g   ",
	"        #aaaa#gh  ",
	" ##    #aaaa#ggh  ",
	"#aa####aaaa#gghh  ",
	"#aaa#i#aaaa#gghh  ",
	"#aaaa#aaaa#gghh   ",
	" #aaaaaaa##ghh    ",
	" #aaaaaa#i#hh     ",
	" ##aaaa#ii#h      ",
	" ##aaa#iiD#       ",
	" #c###iiDD#       ",
	" #cciiiDDc#       ",
	"  ########        ",
};
static const int32 kCheckOnRows = sizeof(kCheckOn) / sizeof(kCheckOn[0]);

static const char* const kRadioOff[] = {
	"   #####     ",
	"  #ccccc#    ",
	" #ccccccc#   ",
	"#ccccccccc#  ",
	"#ccccccccc#g ",
	"#ccccccccc#gh",
	"#ccccccccc#gh",
	"#ccccccccc#gh",
	" #ccccccc#ggh",
	"  #ccccc#gghh",
	"   #####gghh ",
	"    ggggghh  ",
	"     hhhhh   ",
};
static const int32 kRadioOffRows = sizeof(kRadioOff) / sizeof(kRadioOff[0]);

static const char* const kRadioOn[] = {
	"   #####       ",
	"  #ccccc#      ",
	" #ccccccc#     ",
	"#ccc########   ",
	"#cc#aaaaaaaa#  ",
	"#cc#aaaaaaaaa# ",
	"#cc#aaaaaaaa#gg",
	"#ccc########ggh",
	" #ccciiii#ggghh",
	"  #cccDD#hhhhh ",
	"   #####       ",
};
static const int32 kRadioOnRows = sizeof(kRadioOn) / sizeof(kRadioOn[0]);

// the triangle under a slider's bar
static const char* const kTriangle[] = {
	"      #      ",
	"     CD#     ",
	"    CEED#    ",
	"   CEEEED#   ",
	"  CEEEEEED#  ",
	" CEssssssss# ",
	"zzzzzzzzzzzz#",
	"#############",
};
static const int32 kTriangleRows = sizeof(kTriangle) / sizeof(kTriangle[0]);


static rgb_color
mix(rgb_color a, rgb_color b, float amount)
{
	rgb_color result;
	result.red = (uint8)roundf(a.red + (b.red - a.red) * amount);
	result.green = (uint8)roundf(a.green + (b.green - a.green) * amount);
	result.blue = (uint8)roundf(a.blue + (b.blue - a.blue) * amount);
	result.alpha = a.alpha;
	return result;
}


//!	A pixel of a 100% drawing, a block \a unit pixels square at (\a x, \a y).
static void
block(BView* view, float x, float y, float unit, const rgb_color& color)
{
	view->SetHighColor(color);
	view->FillRect(BRect(x, y, x + unit - 1, y + unit - 1));
}


/*!	A rectangle with its corners cut in crisp steps: \a cut pixels off the first
	row, one fewer off the next, and so on.
*/
static void
fill_cut(BView* view, BRect rect, int32 cut, const rgb_color& color,
	float unit = 1)
{
	if (!rect.IsValid())
		return;

	// each step unit pixels square
	const float u = unit;
	view->SetHighColor(color);
	cut = std::min(cut, (int32)floorf((rect.Height() + 1) / 2 / u));
	for (int32 row = 0; row < cut; row++) {
		const float inset = (cut - row) * u;
		view->FillRect(BRect(rect.left + inset, rect.top + row * u,
			rect.right - inset, rect.top + row * u + u - 1));
		view->FillRect(BRect(rect.left + inset, rect.bottom - row * u - u + 1,
			rect.right - inset, rect.bottom - row * u));
	}
	if (rect.top + cut * u <= rect.bottom - cut * u) {
		view->FillRect(BRect(rect.left, rect.top + cut * u, rect.right,
			rect.bottom - cut * u));
	}
}


/*!	Dano's control shape: a one pixel outline with corners cut by two, softened
	by a grey pixel in each step, around \a fill.
*/
static void
draw_plate(BView* view, BRect box, const rgb_color& outline,
	const rgb_color& fill, const rgb_color& corner, float unit = 1)
{
	// each of its pixels at 100% a block unit pixels square
	fill_cut(view, box, 2, outline, unit);
	fill_cut(view, box.InsetByCopy(unit, unit), 1, fill, unit);

	const PixelGrid g(box, unit);
	view->SetHighColor(corner);
	view->FillRect(BRect(g.Left(1), g.Top(0), g.LeftEnd(1), g.TopEnd(0)));
	view->FillRect(BRect(g.Left(0), g.Top(1), g.LeftEnd(0), g.TopEnd(1)));
	view->FillRect(BRect(g.RightStart(1), g.Top(0), g.Right(1), g.TopEnd(0)));
	view->FillRect(BRect(g.RightStart(0), g.Top(1), g.Right(0), g.TopEnd(1)));
	view->FillRect(BRect(g.Left(1), g.BottomStart(0), g.LeftEnd(1),
		g.Bottom(0)));
	view->FillRect(BRect(g.Left(0), g.BottomStart(1), g.LeftEnd(0),
		g.Bottom(1)));
	view->FillRect(BRect(g.RightStart(1), g.BottomStart(0), g.Right(1),
		g.Bottom(0)));
	view->FillRect(BRect(g.RightStart(0), g.BottomStart(1), g.Right(0),
		g.Bottom(1)));
}


static void
draw_shadow(BView* view, BRect box, const rgb_color& near, const rgb_color& far,
	float unit = 1)
{
	fill_cut(view, box.OffsetByCopy(2 * unit, 2 * unit), 2, far, unit);
	fill_cut(view, box.OffsetByCopy(unit, unit), 2, near, unit);
}


static BRect
extend_past_open_sides(BRect rect, uint32 borders, float amount)
{
	if ((borders & BControlLook::B_LEFT_BORDER) == 0)
		rect.left -= amount;
	if ((borders & BControlLook::B_TOP_BORDER) == 0)
		rect.top -= amount;
	if ((borders & BControlLook::B_RIGHT_BORDER) == 0)
		rect.right += amount;
	if ((borders & BControlLook::B_BOTTOM_BORDER) == 0)
		rect.bottom += amount;
	return rect;
}


static void
inset_by_borders(BRect& rect, float inset, uint32 borders)
{
	if ((borders & BControlLook::B_LEFT_BORDER) != 0)
		rect.left += inset;
	if ((borders & BControlLook::B_TOP_BORDER) != 0)
		rect.top += inset;
	if ((borders & BControlLook::B_RIGHT_BORDER) != 0)
		rect.right -= inset;
	if ((borders & BControlLook::B_BOTTOM_BORDER) != 0)
		rect.bottom -= inset;
}


static bool
is_flat(uint32 flags)
{
	return (flags & BControlLook::B_FLAT) != 0
		&& (flags & (BControlLook::B_ACTIVATED
			| BControlLook::B_PARTIALLY_ACTIVATED)) == 0
		&& ((flags & (BControlLook::B_HOVER | BControlLook::B_FOCUSED)) == 0
			|| (flags & BControlLook::B_DISABLED) != 0);
}


static rgb_color
outline_color(uint32 flags)
{
	if ((flags & BControlLook::B_DISABLED) != 0)
		return kDisabledLine;
	if ((flags & BControlLook::B_FOCUSED) != 0)
		return ui_color(B_KEYBOARD_NAVIGATION_COLOR);
	return kBlack;
}


static rgb_color
face_color(uint32 flags)
{
	if ((flags & BControlLook::B_DISABLED) != 0)
		return kDisabledFace;
	if ((flags & (BControlLook::B_ACTIVATED
			| BControlLook::B_PARTIALLY_ACTIVATED)) != 0)
		return kPressedFace;
	return kFace;
}


/*!	Draws a table of marks with its top left at (\a x, \a y). A disabled mark is
	only its outline, so it shows the background through it.
*/
static void
draw_mark(BView* view, const char* const* rows, int32 count, float x, float y,
	int32 scale, const rgb_color& base, uint32 flags)
{
	const bool disabled = (flags & BControlLook::B_DISABLED) != 0;
	const rgb_color outline = outline_color(flags);

	for (int32 row = 0; row < count; row++) {
		for (int32 column = 0; rows[row][column] != '\0'; column++) {
			rgb_color color;
			switch (rows[row][column]) {
				case '#': color = outline; break;
				case 'a': color = disabled ? base : kAccent; break;
				case 'c': color = disabled ? base : kFace; break;
				case 'D': color = base; break;
				case 'i': color = disabled ? base
					: (rgb_color){ 168, 164, 168, 255 }; break;
				case 'g':
					if (disabled)
						continue;
					color = (rgb_color){ 144, 148, 144, 255 };
					break;
				case 'h':
					if (disabled)
						continue;
					color = (rgb_color){ 192, 192, 192, 255 };
					break;
				default:
					continue;
			}
			view->SetHighColor(color);
			view->FillRect(BRect(x + column * scale, y + row * scale,
				x + (column + 1) * scale - 1, y + (row + 1) * scale - 1));
		}
	}
}


/*!	How much to enlarge a mark drawn for a \a size pixels square box: whole
	pixels, so that it stays crisp.
*/
static int32
mark_scale(float size, float natural)
{
	return std::max((int32)1, (int32)floorf(size / natural + 0.25f));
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


DanoControlLook::DanoControlLook()
{
}


DanoControlLook::~DanoControlLook()
{
}


//	#pragma mark - buttons


void
DanoControlLook::DrawButtonFrame(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base,
	const rgb_color& background, uint32 flags, uint32 borders)
{
	_DrawDanoButtonFrame(view, rect, updateRect, base, background, flags,
		borders);
}


void
DanoControlLook::DrawButtonFrame(BView* view, BRect& rect,
	const BRect& updateRect, float, const rgb_color& base,
	const rgb_color& background, uint32 flags, uint32 borders)
{
	_DrawDanoButtonFrame(view, rect, updateRect, base, background, flags,
		borders);
}


void
DanoControlLook::DrawButtonFrame(BView* view, BRect& rect,
	const BRect& updateRect, float, float, float, float,
	const rgb_color& base, const rgb_color& background, uint32 flags,
	uint32 borders)
{
	_DrawDanoButtonFrame(view, rect, updateRect, base, background, flags,
		borders);
}


void
DanoControlLook::DrawButtonBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders, orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;
	_DrawFace(view, rect, base, flags, borders);
}


void
DanoControlLook::DrawButtonBackground(BView* view, BRect& rect,
	const BRect& updateRect, float, const rgb_color& base, uint32 flags,
	uint32 borders, orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;
	_DrawFace(view, rect, base, flags, borders);
}


void
DanoControlLook::DrawButtonBackground(BView* view, BRect& rect,
	const BRect& updateRect, float, float, float, float,
	const rgb_color& base, uint32 flags, uint32 borders,
	orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;
	_DrawFace(view, rect, base, flags, borders);
}


void
DanoControlLook::DrawButtonWithPopUpBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders, orientation orientation)
{
	DrawButtonWithPopUpBackground(view, rect, updateRect, 0, 0, 0, 0, base,
		flags, borders, orientation);
}


void
DanoControlLook::DrawButtonWithPopUpBackground(BView* view, BRect& rect,
	const BRect& updateRect, float, const rgb_color& base, uint32 flags,
	uint32 borders, orientation orientation)
{
	DrawButtonWithPopUpBackground(view, rect, updateRect, 0, 0, 0, 0, base,
		flags, borders, orientation);
}


void
DanoControlLook::DrawButtonWithPopUpBackground(BView* view, BRect& rect,
	const BRect& updateRect, float, float, float, float,
	const rgb_color& base, uint32 flags, uint32 borders,
	orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	const BRect face(rect);
	_DrawFace(view, rect, base, flags, borders);

	// same split as Haiku's look, so labels stay where they were
	rect.right -= ComposeSpacing(B_USE_ITEM_SPACING);

	view->PushState();
	const bool disabled = (flags & B_DISABLED) != 0;
	const BRect segment(rect.right + 1, face.top, face.right, face.bottom);
	view->SetHighColor(disabled ? face_color(flags) : kAccent);
	view->FillRect(segment);
	// the divider a pixel wide at 100%, as the outline is
	const float unit = client_ui_unit();
	view->SetHighColor(outline_color(flags));
	view->FillRect(BRect(segment.left, segment.top, segment.left + unit - 1,
		segment.bottom));
	BRect arrow(segment);
	arrow.left += unit;
	_DrawTriangle(view, arrow, B_DOWN_ARROW,
		disabled ? kDisabledLine : kWhite, disabled ? kDisabledLine : kWhite);
	view->PopState();
}


//	#pragma mark - menu fields and menus


void
DanoControlLook::DrawMenuFieldFrame(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base,
	const rgb_color& background, uint32 flags, uint32 borders)
{
	// The box is centred on the menu bar inside, at Dano's size; the field draws
	// the part of it outside the bar, the bar the rest (see
	// DrawMenuFieldBackground()).
	if (!ShouldDraw(view, rect, updateRect))
		return;
	if ((flags & B_BLEND_FRAME) == 0) {
		view->PushState();
		view->SetHighColor(background);
		view->FillRect(rect);
		view->PopState();
	}

	BMenuField* field = dynamic_cast<BMenuField*>(view);
	BMenuBar* menuBar = field != NULL ? field->MenuBar() : NULL;
	if (menuBar != NULL) {
		// BMenuField draws this frame two pixels around its menu bar
		_DrawMenuFieldBox(view, menuBar, rect.InsetByCopy(2, 2), background,
			flags);
	}

	inset_by_borders(rect, 2, borders);
}


void
DanoControlLook::DrawMenuFieldFrame(BView* view, BRect& rect,
	const BRect& updateRect, float, const rgb_color& base,
	const rgb_color& background, uint32 flags, uint32 borders)
{
	DrawMenuFieldFrame(view, rect, updateRect, base, background, flags,
		borders);
}


void
DanoControlLook::DrawMenuFieldFrame(BView* view, BRect& rect,
	const BRect& updateRect, float, float, float, float,
	const rgb_color& base, const rgb_color& background, uint32 flags,
	uint32 borders)
{
	DrawMenuFieldFrame(view, rect, updateRect, base, background, flags,
		borders);
}


void
DanoControlLook::DrawMenuFieldBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, bool popupIndicator,
	uint32 flags)
{
	DrawMenuFieldBackground(view, rect, updateRect, 0, 0, 0, 0, base,
		popupIndicator, flags);
}


void
DanoControlLook::DrawMenuFieldBackground(BView* view, BRect& rect,
	const BRect& updateRect, float, const rgb_color& base,
	bool popupIndicator, uint32 flags)
{
	DrawMenuFieldBackground(view, rect, updateRect, 0, 0, 0, 0, base,
		popupIndicator, flags);
}


void
DanoControlLook::DrawMenuFieldBackground(BView* view, BRect& rect,
	const BRect& updateRect, float, float, float, float,
	const rgb_color& base, bool popupIndicator, uint32 flags)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	// Dano puts the arrow on the left. Haiku's menu field reserves that room on
	// the right, as item margins; swap them so the text moves over. A menu item
	// reads its margins as it draws, and their sum, so the field's size, is
	// unchanged.
	BMenuBar* menuBar = dynamic_cast<BMenuBar*>(view);
	if (menuBar != NULL && popupIndicator) {
		MenuMargins menu(menuBar);
		float left, top, right, bottom;
		menu.GetItemMargins(&left, &top, &right, &bottom);
		if (right > left)
			menu.SetItemMargins(right, top, left, bottom);
	}

	rgb_color background = ui_color(B_PANEL_BACKGROUND_COLOR);
	if (view->Parent() != NULL
		&& view->Parent()->ViewColor() != B_TRANSPARENT_COLOR)
		background = view->Parent()->ViewColor();

	view->PushState();
	view->SetHighColor(background);
	view->FillRect(rect);
	view->PopState();

	if (menuBar == NULL) {
		_DrawFace(view, rect, base, flags & ~B_ACTIVATED, B_ALL_BORDERS);
		return;
	}

	rect = _DrawMenuFieldBox(view, menuBar, rect, background, flags);
}


/*!	Dano's menu field: a box with the panel's colour inside, a soft shadow, and a
	blue tab with a white arrow on the left, ending a little past the item's
	text. Haiku draws a menu field's frame in the field around its menu bar and
	its background in the bar; both call this with the bar's rect in their own
	coordinates, and each draws the part that falls in its view. Returns what is
	right of the tab.
*/
BRect
DanoControlLook::_DrawMenuFieldBox(BView* view, BMenuBar* menuBar, BRect bar,
	const rgb_color& background, uint32 flags)
{
	// each of its pixels at 100% a block unit pixels square
	const float u = client_ui_unit();

	// where the item's text ends, and whether it has an arrow: the difference
	// between the item margins
	float right = bar.right;
	if (BMenuItem* item = menuBar->ItemAt(0)) {
		right = std::min(bar.right,
			bar.left + floorf(item->Frame().right) + 3 * u);
	}
	MenuMargins menu(menuBar);
	float left, top, padRight, bottom;
	menu.GetItemMargins(&left, &top, &padRight, &bottom);
	const bool arrow = fabsf(left - padRight) > 0;

	font_height fontHeight;
	menuBar->GetFontHeight(&fontHeight);
	const float height = std::max(
		ceilf(fontHeight.ascent + fontHeight.descent) + 2 * u,
		roundf(19 * client_ui_scale()));
	const float middle = floorf((bar.top + bar.bottom + 1) / 2);
	const BRect box(bar.left, middle - floorf(height / 2), right - 1,
		middle - floorf(height / 2) + height - 1);

	const bool disabled = (flags & B_DISABLED) != 0;

	view->PushState();
	if (!disabled)
		draw_shadow(view, box, kShadowNear, kShadowFar, u);
	draw_plate(view, box, outline_color(flags & ~B_ACTIVATED), background,
		disabled ? mix(kDisabledLine, background, 0.5f) : kCorner, u);

	BRect face = box.InsetByCopy(u, u);
	if (arrow) {
		const float tabWidth = 9 * u;
		BRect tab(face.left, face.top, face.left + tabWidth - 1, face.bottom);

		// its outer corners follow the box's
		view->SetHighColor(disabled ? background : kAccent);
		view->FillRect(BRect(tab.left + u, tab.top, tab.right, tab.bottom));
		view->FillRect(BRect(tab.left, tab.top + u, tab.left + u - 1,
			tab.bottom - u));

		view->SetHighColor(outline_color(flags & ~B_ACTIVATED));
		view->FillRect(BRect(tab.right + 1, box.top, tab.right + u,
			box.bottom));

		// a small solid arrow pointing right
		const rgb_color color = disabled ? kDisabledLine : kWhite;
		const float x = tab.left + 3 * u;
		const float y = floorf((tab.top + tab.bottom + 1 - u) / 2);
		view->SetHighColor(color);
		for (int32 column = 0; column < 3; column++) {
			view->FillRect(BRect(x + column * u, y - (2 - column) * u,
				x + column * u + u - 1, y + (2 - column) * u + u - 1));
		}

		face.left = tab.right + u + 1;
	}
	view->PopState();

	return face;
}


void
DanoControlLook::DrawMenuFieldBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;
	_DrawFace(view, rect, base, flags, borders);
}


void
DanoControlLook::DrawMenuBarBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	// a highlight along the top and left; two shades along the bottom, each
	// a pixel wide at 100%
	const float unit = client_ui_unit();
	const rgb_color light = mix(base, kWhite, 0.6f);
	for (int32 i = 0; i < (int32)unit; i++)
		_DrawFrame(view, rect, light, light, base, kFrameInner, borders);

	view->PushState();
	if ((borders & B_BOTTOM_BORDER) != 0) {
		view->SetHighColor(kFrameOuter);
		view->FillRect(BRect(rect.left, rect.bottom - unit + 1, rect.right,
			rect.bottom));
	}

	// menus draw their items in the view's colours afterwards: leave them
	BRect fill(rect);
	if ((borders & B_BOTTOM_BORDER) != 0)
		fill.bottom -= unit;
	view->SetHighColor(base);
	view->FillRect(fill);
	view->PopState();
}


void
DanoControlLook::DrawMenuBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	// a white edge along the top and left, inside the window's own border,
	// a pixel wide at 100%
	for (int32 i = 0; i < (int32)client_ui_unit(); i++)
		_DrawFrame(view, rect, kFace, kFace, base, base, borders);

	view->PushState();
	view->SetHighColor(base);
	view->FillRect(rect);
	view->PopState();
}


void
DanoControlLook::DrawMenuItemBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	// BMenuItem draws its label in the view's high colour right after this, so
	// it must be left as it was
	view->PushState();

	// a blue bar with a dark outline and softly cut corners, each of its
	// pixels at 100% a block of the scale's whole pixels
	const float unit = client_ui_unit();
	fill_cut(view, rect, 1, mix(base, kBlack, 0.6f), unit);
	fill_cut(view, rect.InsetByCopy(unit, unit), 0, base, unit);

	view->PopState();

	rect.InsetBy(unit, unit);
}


//	#pragma mark - text, check boxes, radio buttons, groups


void
DanoControlLook::DrawTextControlBorder(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	uint32 borders)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	const bool disabled = (flags & B_DISABLED) != 0;
	const BRect outer(rect);

	rgb_color outline = outline_color(flags);
	if (!disabled && (flags & B_INVALID) != 0)
		outline = ui_color(B_FAILURE_COLOR);

	view->PushState();

	// the black line, then a grey one along the top and left that the white
	// field shows inside; the right and bottom go straight to the field.
	// Each is a pixel wide at 100%.
	const int32 unit = (int32)client_ui_unit();
	for (int32 i = 0; i < unit; i++)
		_DrawFrame(view, rect, outline, outline, outline, outline, borders);
	const rgb_color inner = disabled ? base : kFieldInner;
	const rgb_color field = disabled ? base
		: ui_color(B_DOCUMENT_BACKGROUND_COLOR);
	for (int32 i = 0; i < unit; i++)
		_DrawFrame(view, rect, inner, inner, field, field, borders);

	// softened corners
	if (borders == B_ALL_BORDERS) {
		const rgb_color corner = disabled ? mix(kDisabledLine, base, 0.5f)
			: kCorner;
		const PixelGrid g(outer, unit);
		block(view, g.Left(0), g.Top(0), unit, base);
		block(view, g.RightStart(0), g.Top(0), unit, base);
		block(view, g.Left(0), g.BottomStart(0), unit, base);
		block(view, g.RightStart(0), g.BottomStart(0), unit, base);
		block(view, g.Left(1), g.Top(0), unit, corner);
		block(view, g.Left(0), g.Top(1), unit, corner);
		block(view, g.RightStart(1), g.Top(0), unit, corner);
		block(view, g.RightStart(0), g.Top(1), unit, corner);
		block(view, g.Left(1), g.BottomStart(0), unit, corner);
		block(view, g.Left(0), g.BottomStart(1), unit, corner);
		block(view, g.RightStart(1), g.BottomStart(0), unit, corner);
		block(view, g.RightStart(0), g.BottomStart(1), unit, corner);
		block(view, g.Left(1), g.Top(1), unit, outline);
		block(view, g.RightStart(1), g.Top(1), unit, outline);
		block(view, g.Left(1), g.BottomStart(1), unit, outline);
		block(view, g.RightStart(1), g.BottomStart(1), unit, outline);
	}

	view->PopState();
}


void
DanoControlLook::DrawCheckBox(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();

	// whole units, as at 100%
	const int32 unit = (int32)client_ui_unit();
	const int32 scale = mark_scale((rect.Width() + 1) / unit, 10) * unit;
	const float left = rect.left + floorf((rect.Width() + 1 - 10 * scale) / 2);
	const float top = rect.top + floorf((rect.Height() + 1 - 10 * scale) / 2);

	if ((flags & B_ACTIVATED) != 0) {
		draw_mark(view, kCheckOn, kCheckOnRows, left - 3 * scale,
			top - 5 * scale, scale, base, flags);
	} else {
		draw_mark(view, kCheckOff, kCheckOffRows, left, top, scale, base, flags);
		if ((flags & B_PARTIALLY_ACTIVATED) != 0) {
			view->SetHighColor(outline_color(flags));
			view->FillRect(BRect(left + 2 * scale, top + 4 * scale,
				left + 8 * scale - 1, top + 6 * scale - 1));
		}
	}

	view->PopState();
}


void
DanoControlLook::DrawRadioButton(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();

	// whole units, as at 100%
	const int32 unit = (int32)client_ui_unit();
	const int32 scale = mark_scale((rect.Width() + 1) / unit, 11) * unit;
	const float left = rect.left + floorf((rect.Width() + 1 - 11 * scale) / 2);
	const float top = rect.top + floorf((rect.Height() + 1 - 11 * scale) / 2);

	if ((flags & (B_ACTIVATED | B_PARTIALLY_ACTIVATED)) != 0)
		draw_mark(view, kRadioOn, kRadioOnRows, left, top, scale, base, flags);
	else
		draw_mark(view, kRadioOff, kRadioOffRows, left, top, scale, base, flags);

	view->PopState();
}


void
DanoControlLook::DrawGroupFrame(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 borders)
{
	if (dynamic_cast<BTabView*>(view) != NULL) {
		// a tab's page continues its tab: white on the top and left, dark on the
		// right and bottom, a pixel wide at 100% as the tab's lines
		for (int32 i = 0; i < (int32)client_ui_unit(); i++)
			_DrawFrame(view, rect, kWhite, kWhite, kTabDark, kTabDark, borders);
		return;
	}
	if (borders != B_ALL_BORDERS) {
		ForwardingControlLook::DrawGroupFrame(view, rect, updateRect, base,
			borders);
		return;
	}

	// One grey line with stepped corners, and a thick band along the top that
	// the label interrupts; BBox draws that over it afterwards. Each of their
	// pixels at 100% is a block of the scale's whole pixels.
	const float u = client_ui_unit();
	view->PushState();
	fill_cut(view, rect, 2, kGroup, u);
	fill_cut(view, rect.InsetByCopy(u, u), 1, base, u);

	BRect band(rect.left, rect.top - 2 * u, rect.right, rect.top + 3 * u - 1);
	if (band.top < view->Bounds().top)
		band.top = view->Bounds().top;
	const PixelGrid g(band, u);
	view->SetHighColor(kGroup);
	view->FillRect(BRect(g.Left(2), band.top, g.Right(2), band.bottom));
	view->FillRect(BRect(g.Left(1), g.Top(1), g.LeftEnd(1), band.bottom));
	view->FillRect(BRect(g.RightStart(1), g.Top(1), g.Right(1), band.bottom));
	view->FillRect(BRect(g.Left(0), g.Top(2), g.LeftEnd(0), band.bottom));
	view->FillRect(BRect(g.RightStart(0), g.Top(2), g.Right(0), band.bottom));
	view->PopState();

	rect.InsetBy(3 * u, 3 * u);
}


//	#pragma mark - scroll bars


void
DanoControlLook::DrawScrollViewFrame(BView* view, BRect& rect,
	const BRect& updateRect, BRect verticalScrollBarFrame,
	BRect horizontalScrollBarFrame, const rgb_color& base,
	border_style borderStyle, uint32 flags, uint32 borders)
{
	BRect outer(rect);
	ForwardingControlLook::DrawScrollViewFrame(view, outer, updateRect,
		verticalScrollBarFrame, horizontalScrollBarFrame, base, borderStyle,
		flags, borders);
	BRect result(outer);

	if (borderStyle != B_FANCY_BORDER) {
		rect = result;
		return;
	}

	// Haiku's look has laid out and painted what goes inside; give it Dano's
	// sunken edge: two lines dark along the top and left, a white one outside
	// a dark one along the bottom and right.
	// Each line is as wide as Haiku's look made room for it.
	outer = rect;
	view->PushState();
	for (int32 i = 0; i < client_line_width(0); i++) {
		_DrawFrame(view, outer, kFrameOuter, kFrameOuter, kWhite, kWhite,
			borders);
	}
	if ((flags & B_FOCUSED) == 0) {
		for (int32 i = 0; i < client_line_width(1); i++) {
			_DrawFrame(view, outer, kFrameInner, kFrameInner, kFrameInner,
				kFrameInner, borders);
		}
	}
	view->PopState();

	rect = result;
}


void
DanoControlLook::DrawScrollBarButton(BView* view, BRect rect,
	const BRect& updateRect, const rgb_color& base, const rgb_color& text,
	uint32 flags, int32 direction, orientation orientation, bool down)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();
	view->ClipToRect(rect);

	const bool disabled = (flags & B_DISABLED) != 0;
	const rgb_color face = down ? kTrough : base;

	// the edge a pixel wide at 100%
	BRect inner(rect);
	for (int32 i = 0; i < (int32)client_ui_unit(); i++) {
		if (down) {
			_DrawFrame(view, inner, kButtonEdge, kButtonEdge, kWhite, kWhite);
		} else {
			_DrawFrame(view, inner, disabled ? base : kWhite,
				disabled ? base : kWhite, kButtonEdge, kButtonEdge);
		}
	}
	view->SetHighColor(face);
	view->FillRect(inner);

	_DrawTriangle(view, inner, direction,
		disabled ? mix(kArrow, base, 0.6f) : kArrow,
		disabled ? base : kArrowFill);

	view->PopState();
}


void
DanoControlLook::DrawScrollBarBackground(BView* view, BRect& rect1,
	BRect& rect2, const BRect& updateRect, const rgb_color& base,
	uint32 flags, orientation orientation)
{
	DrawScrollBarBackground(view, rect1, updateRect, base, flags,
		orientation);
	DrawScrollBarBackground(view, rect2, updateRect, base, flags,
		orientation);

	// the thumb's shadow falls on the part of the trough after it
	if ((flags & B_DISABLED) == 0 && rect2.IsValid()) {
		// a pixel wide at 100%
		const float unit = client_ui_unit();
		view->PushState();
		view->SetHighColor(kThumbEnd);
		if (orientation == B_HORIZONTAL) {
			view->FillRect(BRect(rect2.left, rect2.top,
				rect2.left + unit - 1, rect2.bottom));
		} else {
			view->FillRect(BRect(rect2.left, rect2.top, rect2.right,
				rect2.top + unit - 1));
		}
		view->PopState();
	}
}


void
DanoControlLook::DrawScrollBarBackground(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();
	view->ClipToRect(rect);
	view->SetDrawingMode(B_OP_COPY);

	if ((flags & B_DISABLED) != 0) {
		view->SetHighColor(mix(kTrough, base, 0.5f));
		view->FillRect(rect);
		view->PopState();
		return;
	}

	view->SetHighColor(kTrough);
	view->FillRect(rect);

	// sunken: darker along the side the light comes from; two pixels and
	// one at 100%
	const float u = client_ui_unit();
	view->SetHighColor(kTroughEdge);
	if (orientation == B_HORIZONTAL) {
		view->FillRect(BRect(rect.left, rect.top, rect.right,
			rect.top + 2 * u - 1));
		view->SetHighColor(base);
		view->FillRect(BRect(rect.left, rect.bottom - u + 1, rect.right,
			rect.bottom));
	} else {
		view->FillRect(BRect(rect.left, rect.top, rect.left + 2 * u - 1,
			rect.bottom));
		view->SetHighColor(base);
		view->FillRect(BRect(rect.right - u + 1, rect.top, rect.right,
			rect.bottom));
	}

	view->PopState();
}


void
DanoControlLook::DrawScrollBarThumb(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	orientation orientation, uint32 knobStyle)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();
	view->ClipToRect(rect);

	if ((flags & B_DISABLED) != 0) {
		view->SetHighColor(mix(kTrough, base, 0.5f));
		view->FillRect(rect);
		view->PopState();
		return;
	}

	// each pixel of the 100% drawing a block of the scale's whole pixels
	const float u = client_ui_unit();
	BRect inner(rect);
	for (int32 i = 0; i < (int32)u; i++)
		_DrawFrame(view, inner, kWhite, kWhite, kTroughEdge, kTroughEdge);
	view->SetHighColor(base);
	view->FillRect(inner);

	// three small raised bars across the middle, whatever the knob style
	const float along = floorf(((orientation == B_HORIZONTAL
		? inner.Width() : inner.Height()) + 1) / u) - 1;
	const float across = floorf(((orientation == B_HORIZONTAL
		? inner.Height() : inner.Width()) + 1) / u) - 1;
	if (along >= 14 && across >= 5) {
		// where the middle bar's middle block starts
		const BPoint center(floorf((inner.left + inner.right + 1 - u) / 2),
			floorf((inner.top + inner.bottom + 1 - u) / 2));
		const float reach = (floorf(std::min(across, 12.0f) / 2) - 2) * u;
		for (int32 i = -1; i <= 1; i++) {
			BRect bar;
			if (orientation == B_HORIZONTAL) {
				const float x = center.x + i * 4 * u;
				bar.Set(x - u, center.y - reach, x + 2 * u - 1,
					center.y + reach + u - 1);
			} else {
				const float y = center.y + i * 4 * u;
				bar.Set(center.x - reach, y - u, center.x + reach + u - 1,
					y + 2 * u - 1);
			}
			for (int32 j = 0; j < (int32)u; j++) {
				_DrawFrame(view, bar, kWhite, kWhite, kTroughEdge,
					kTroughEdge);
			}
		}
	}

	view->PopState();
}


void
DanoControlLook::DrawArrowShape(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 direction,
	uint32 flags, float tint)
{
	if (direction > B_DOWN_ARROW) {
		ForwardingControlLook::DrawArrowShape(view, rect, updateRect, base,
			direction, flags, tint);
		return;
	}
	if (!ShouldDraw(view, rect, updateRect))
		return;

	const bool disabled = (flags & B_DISABLED) != 0;
	_DrawTriangle(view, rect, direction,
		disabled ? mix(kArrow, base, 0.6f) : kArrow,
		disabled ? base : kArrowFill);
}


//	#pragma mark - sliders


rgb_color
DanoControlLook::SliderBarColor(const rgb_color& base)
{
	return kGroove;
}


void
DanoControlLook::DrawSliderBar(BView* view, BRect rect,
	const BRect& updateRect, const rgb_color& base, rgb_color leftFillColor,
	rgb_color rightFillColor, float sliderScale, uint32 flags,
	orientation orientation)
{
	if (leftFillColor == rightFillColor) {
		DrawSliderBar(view, rect, updateRect, base, leftFillColor, flags,
			orientation);
		return;
	}

	// each side through the one-colour version, clipped wide enough for the
	// thicker bar it draws
	const float grow = 2 * client_ui_unit();
	BRect leftSide(rect);
	BRect rightSide(rect);
	if (orientation == B_HORIZONTAL) {
		leftSide.InsetBy(0, -grow);
		rightSide.InsetBy(0, -grow);
		const float position = floorf(rect.left + 2
			+ (rect.Width() - 2) * sliderScale);
		leftSide.right = position - 1;
		rightSide.left = position;
	} else {
		leftSide.InsetBy(-grow, 0);
		rightSide.InsetBy(-grow, 0);
		const float position = floorf(rect.top + 2
			+ (rect.Height() - 2) * (1.0f - sliderScale));
		leftSide.top = position;
		rightSide.bottom = position - 1;
	}

	view->PushState();
	view->ClipToRect(leftSide);
	DrawSliderBar(view, rect, updateRect, base, leftFillColor, flags,
		orientation);
	view->PopState();

	view->PushState();
	view->ClipToRect(rightSide);
	DrawSliderBar(view, rect, updateRect, base, rightFillColor, flags,
		orientation);
	view->PopState();
}


void
DanoControlLook::DrawSliderBar(BView* view, BRect rect,
	const BRect& updateRect, const rgb_color& base, rgb_color fillColor,
	uint32 flags, orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	// each of its pixels at 100% a block u pixels square
	const float u = client_ui_unit();

	// BSlider asks for a thinner bar than Dano's; its thumb covers the extra
	if (orientation == B_HORIZONTAL)
		rect.InsetBy(0, -2 * u);
	else
		rect.InsetBy(-2 * u, 0);

	const bool disabled = (flags & B_DISABLED) != 0;

	view->PushState();

	draw_plate(view, rect, disabled ? kDisabledLine : kBlack,
		disabled ? base : fillColor, disabled ? base : kShadowFar, u);

	// shaded inside along the top and left, as if sunken
	if (!disabled && fillColor == kGroove) {
		const PixelGrid g(rect.InsetByCopy(u, u), u);
		view->SetHighColor(kGrooveEdge);
		view->FillRect(BRect(g.Left(1), g.Top(0), g.Right(1), g.TopEnd(0)));
		view->FillRect(BRect(g.Left(0), g.Top(1), g.LeftEnd(0), g.Bottom(1)));
		view->SetHighColor(kGrooveInner);
		view->FillRect(BRect(g.Left(2), g.Top(1), g.Right(1), g.TopEnd(1)));
		view->FillRect(BRect(g.Left(1), g.Top(2), g.LeftEnd(1), g.Bottom(1)));
	}

	view->PopState();
}


void
DanoControlLook::DrawSliderHashMarks(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, int32 count,
	hash_mark_location location, uint32 flags, orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect) || count < 2
		|| location == B_HASH_MARKS_NONE) {
		return;
	}

	// small dots inside the bar, which BSlider centres this rect on
	view->PushState();
	view->SetHighColor((flags & B_DISABLED) != 0 ? kDisabledLine
		: (rgb_color){ 88, 92, 88, 255 });
	// a pixel by two at 100%
	const float u = client_ui_unit();
	if (orientation == B_HORIZONTAL) {
		const float y = floorf((rect.top + rect.bottom) / 2) - (u - 1);
		const float step = (rect.Width() - 2 * u) / (count - 1);
		for (int32 i = 0; i < count; i++) {
			const float x = floorf(rect.left + u + i * step);
			view->FillRect(BRect(x, y, x + u - 1, y + 2 * u - 1));
		}
	} else {
		const float x = floorf((rect.left + rect.right) / 2) - (u - 1);
		const float step = (rect.Height() - 2 * u) / (count - 1);
		for (int32 i = 0; i < count; i++) {
			const float y = floorf(rect.top + u + i * step);
			view->FillRect(BRect(x, y, x + 2 * u - 1, y + u - 1));
		}
	}
	view->PopState();
}


void
DanoControlLook::DrawSliderThumb(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();

	const bool disabled = (flags & B_DISABLED) != 0;

	// each of its pixels at 100% a block u pixels square
	const float u = client_ui_unit();

	// room for the shadow on the right and bottom; eleven pixels across
	BRect knob(rect);
	knob.right -= 2 * u;
	knob.bottom -= 2 * u;
	if (orientation == B_HORIZONTAL) {
		const float width = std::min(knob.Width(), 11 * u - 1);
		knob.left += floorf((knob.Width() - width) / 2);
		knob.right = knob.left + width;
	} else {
		const float height = std::min(knob.Height(), 11 * u - 1);
		knob.top += floorf((knob.Height() - height) / 2);
		knob.bottom = knob.top + height;
	}

	if (!disabled)
		draw_shadow(view, knob, kShadowNear, kShadowFar, u);
	draw_plate(view, knob, outline_color(flags & ~B_ACTIVATED),
		disabled ? base : kThumb, disabled ? base : kCorner, u);

	// a short dash in the middle
	const float x = floorf((knob.left + knob.right + 1 - u) / 2);
	const float y = floorf((knob.top + knob.bottom + 1 - u) / 2);
	view->SetHighColor(disabled ? kDisabledLine : kBlack);
	if (orientation == B_HORIZONTAL)
		view->FillRect(BRect(x, y, x + u - 1, y + 2 * u - 1));
	else
		view->FillRect(BRect(x, y, x + 2 * u - 1, y + u - 1));

	view->PopState();

	rect = knob.InsetByCopy(2 * u, 2 * u);
}


void
DanoControlLook::DrawSliderTriangle(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, uint32 flags,
	orientation orientation)
{
	DrawSliderTriangle(view, rect, updateRect, base, kThumb, flags,
		orientation);
}


void
DanoControlLook::DrawSliderTriangle(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, const rgb_color& fill,
	uint32 flags, orientation orientation)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	if (orientation != B_HORIZONTAL) {
		ForwardingControlLook::DrawSliderTriangle(view, rect, updateRect, base, fill,
			flags, orientation);
		return;
	}

	// each of its pixels a block u pixels square
	const float u = client_ui_unit();
	const bool disabled = (flags & B_DISABLED) != 0;
	const float left = floorf((rect.left + rect.right + 1 - u) / 2) - 6 * u;
	const float top = rect.bottom - kTriangleRows * u + 1;

	view->PushState();
	for (int32 row = 0; row < kTriangleRows; row++) {
		for (int32 column = 0; kTriangle[row][column] != '\0'; column++) {
			rgb_color color;
			switch (kTriangle[row][column]) {
				case '#': color = outline_color(flags & ~B_ACTIVATED); break;
				case 'C': color = (rgb_color){ 120, 120, 120, 255 }; break;
				case 'D': color = (rgb_color){ 200, 200, 200, 255 }; break;
				case 'E': color = (rgb_color){ 224, 228, 224, 255 }; break;
				case 's': color = kFieldInner; break;
				case 'z': color = (rgb_color){ 96, 100, 96, 255 }; break;
				default:
					continue;
			}
			if (disabled)
				color = mix(color, base, 0.6f);
			view->SetHighColor(color);
			view->FillRect(BRect(left + column * u, top + row * u,
				left + column * u + u - 1, top + row * u + u - 1));
		}
	}
	view->PopState();
}


//	#pragma mark - status bars


void
DanoControlLook::DrawStatusBar(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base, const rgb_color& barColor,
	float progressPosition)
{
	if (!ShouldDraw(view, rect, updateRect))
		return;

	view->PushState();

	// each pixel of the 100% drawing a block of the scale's whole pixels
	const float u = client_ui_unit();
	const int32 lines = (int32)u;
	fill_cut(view, rect, 1, kBlack, u);
	const PixelGrid g(rect, u);
	block(view, g.Left(0), g.Top(0), u, base);
	block(view, g.RightStart(0), g.Top(0), u, base);
	block(view, g.Left(0), g.BottomStart(0), u, base);
	block(view, g.RightStart(0), g.BottomStart(0), u, base);

	BRect inner = rect.InsetByCopy(u, u);
	const float split = std::max(inner.left - 1,
		std::min(floorf(progressPosition), inner.right));

	if (split >= inner.left) {
		BRect full(inner.left, inner.top, split, inner.bottom);
		for (int32 i = 0; i < lines; i++) {
			_DrawFrame(view, full, mix(barColor, kBlack, 0.3f),
				mix(barColor, kBlack, 0.3f), barColor, barColor,
				B_LEFT_BORDER | B_TOP_BORDER);
		}
		for (int32 i = 0; i < lines; i++) {
			_DrawFrame(view, full, mix(barColor, kBlack, 0.15f),
				mix(barColor, kBlack, 0.15f), barColor, barColor,
				B_LEFT_BORDER | B_TOP_BORDER);
		}
		view->SetHighColor(barColor);
		view->FillRect(full);
	}

	if (split < inner.right) {
		BRect empty(split + 1, inner.top, inner.right, inner.bottom);
		if (split >= inner.left) {
			view->SetHighColor(kBlack);
			view->FillRect(BRect(empty.left, empty.top, empty.left + u - 1,
				empty.bottom));
			empty.left += u;
		}
		for (int32 i = 0; i < lines; i++) {
			_DrawFrame(view, empty, kStatusEdge, kStatusEdge, kStatusEmpty,
				kStatusEmpty, B_LEFT_BORDER | B_TOP_BORDER);
		}
		for (int32 i = 0; i < lines; i++) {
			_DrawFrame(view, empty, kStatusInner, kStatusInner, kStatusEmpty,
				kStatusEmpty, B_LEFT_BORDER | B_TOP_BORDER);
		}
		view->SetHighColor(kStatusEmpty);
		view->FillRect(empty);
	}

	view->PopState();
}


//	#pragma mark - tabs


void
DanoControlLook::DrawTabFrame(BView* view, BRect& rect,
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

	// the strip behind the tabs, with the page's white top edge along it
	view->SetHighColor(base);
	view->FillRect(rect);

	if (borderStyle == B_NO_BORDER)
		return;

	// a pixel high at 100%
	view->SetHighColor(kWhite);
	view->FillRect(BRect(rect.left, rect.bottom - client_ui_unit() + 1,
		rect.right, rect.bottom));
}


void
DanoControlLook::DrawActiveTab(BView* view, BRect& rect,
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
	_DrawTab(view, rect, base, flags, true);
}


void
DanoControlLook::DrawInactiveTab(BView* view, BRect& rect,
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
	_DrawTab(view, rect, base, flags, false);
}


//	#pragma mark - borders


void
DanoControlLook::DrawBorder(BView* view, BRect& rect, const BRect& updateRect,
	const rgb_color& base, border_style borderStyle, uint32 flags,
	uint32 borders)
{
	if (dynamic_cast<BTabView*>(view) == NULL || borderStyle == B_NO_BORDER) {
		ForwardingControlLook::DrawBorder(view, rect, updateRect, base, borderStyle,
			flags, borders);
		return;
	}

	// a tab's page continues its tab: white on the top and left, dark on the
	// right and bottom, and the same room as Haiku's look takes; each line a
	// pixel wide at 100%
	const int32 unit = (int32)client_ui_unit();
	for (int32 i = 0; i < unit; i++)
		_DrawFrame(view, rect, kWhite, kWhite, kTabDark, kTabDark, borders);
	if (borderStyle == B_FANCY_BORDER) {
		for (int32 i = 0; i < unit; i++)
			_DrawFrame(view, rect, base, base, base, base, borders);
	}
}


//	#pragma mark - labels


void
DanoControlLook::DrawLabel(BView* view, const char* label, const BBitmap* icon,
	BRect rect, const BRect& updateRect, const rgb_color& base, uint32 flags,
	const BAlignment& alignment, const rgb_color* textColor)
{
	if (textColor == NULL && (flags & B_ACTIVATED) != 0
		&& dynamic_cast<BButton*>(view) != NULL) {
		textColor = &kPressedLabel;
	}
	ForwardingControlLook::DrawLabel(view, label, icon, rect, updateRect, base,
		flags, alignment, textColor);
}


//	#pragma mark - private


/*!	Dano's button: a one pixel black outline with cut corners and a shadow two
	pixels wide on the bottom right. There are two pixels above the outline, to
	balance those below it. A default button sits on a black-edged blue plate
	that takes five pixels, and has its shadow in the plate's darker blues.
*/
void
DanoControlLook::_DrawDanoButtonFrame(BView* view, BRect& rect,
	const BRect& updateRect, const rgb_color& base,
	const rgb_color& background, uint32 flags, uint32 borders)
{
	if (!rect.IsValid())
		return;

	// each pixel of the 100% drawing a block unit pixels square
	const float unit = client_ui_unit();

	if (is_flat(flags)) {
		// the room the outline and the row round it take
		for (int32 i = 0; i < 2 * (int32)unit; i++) {
			_DrawFrame(view, rect, background, background, background,
				background, borders);
		}
		return;
	}

	const bool blend = (flags & B_BLEND_FRAME) != 0;
	const bool disabled = (flags & B_DISABLED) != 0;
	const bool isDefault = (flags & B_DEFAULT_BUTTON) != 0;

	view->PushState();
	view->ClipToRect(rect);
	if (blend)
		view->SetDrawingMode(B_OP_ALPHA);
	else {
		view->SetHighColor(background);
		view->FillRect(rect);
	}

	_FitButtonHeight(view, rect, flags, borders);

	const rgb_color outline = outline_color(flags);
	const rgb_color face = face_color(flags);
	const rgb_color corner = disabled ? mix(kDisabledLine, background, 0.5f)
		: kCorner;

	if (isDefault) {
		// the plate reaches out at each end by twice what the button grows by
		const float growth = client_default_button_growth();
		const BRect plate = extend_past_open_sides(rect, borders, 8 * unit);
		fill_cut(view, plate, 2, disabled ? kDisabledLine : kBlack, unit);
		fill_cut(view, plate.InsetByCopy(unit, unit), 1,
			disabled ? mix(kAccent, background, 0.6f) : kAccent, unit);

		BRect box(rect.left + 2 * growth, rect.top + 2 * unit,
			rect.right - 2 * growth, rect.bottom - 2 * unit);
		box = extend_past_open_sides(box, borders, 8 * unit);
		if (!disabled) {
			fill_cut(view, box.OffsetByCopy(2 * unit, unit), 2, kAccentFar,
				unit);
			fill_cut(view, box.OffsetByCopy(unit, unit), 2, kAccentNear, unit);
		}
		draw_plate(view, box, outline, face, kAccentFar, unit);
		inset_by_borders(rect, 2 * unit + growth, borders);
	} else {
		BRect box(rect.left, rect.top + 2 * unit, rect.right - 2 * unit,
			rect.bottom - 2 * unit);
		box = extend_past_open_sides(box, borders, 8 * unit);
		if (!disabled)
			draw_shadow(view, box, kShadowNear, kShadowFar, unit);
		draw_plate(view, box, outline, face, corner, unit);

		// the same room for the label as Haiku's, centred in the outline
		rect = box;
		rect.left -= unit;
		rect.right += unit;
		inset_by_borders(rect, 2 * unit, borders);
		rect.top = std::min(rect.top, box.top + unit);
		rect.bottom = std::max(rect.bottom, box.bottom - unit);
	}

	view->PopState();
}


/*!	BButton sizes itself for more than Dano's 21 pixel outline. When \a rect is
	the height BButton would choose on its own, the button is drawn at Dano's
	height, centred; BButton centres its label in whatever rect it gets back, so
	the label follows. Taller buttons (icons, explicit sizes) are left alone.
*/
void
DanoControlLook::_FitButtonHeight(BView* view, BRect& rect, uint32 flags,
	uint32 borders)
{
	if ((borders & (B_TOP_BORDER | B_BOTTOM_BORDER))
			!= (B_TOP_BORDER | B_BOTTOM_BORDER))
		return;

	font_height fontHeight;
	view->GetFontHeight(&fontHeight);
	const float textHeight = ceilf(fontHeight.ascent + fontHeight.descent);
	const bool isDefault = (flags & B_DEFAULT_BUTTON) != 0;

	// Dano's sizes at the user interface scale; the rows round it are as
	// many pixels as one at 100% (see _DrawDanoButtonFrame())
	const float scale = client_ui_scale();
	const float rows = client_ui_unit();

	// what BButton::_ValidatePreferredSize() would pick, give or take
	const float automatic = std::max(ceilf(textHeight * 1.8f),
		textHeight + roundf(12 * scale)
			+ (isDefault ? 2 * client_default_button_growth() : 0));
	// the outline, the two rows above and the shadow's two below
	const float wanted = std::max(textHeight + roundf(5 * scale),
		roundf(21 * scale)) + 4 * rows;

	// BButton's own height is a pixel more than that at 100%, and as many
	// pixels as that pixel scaled at the scale
	const float height = rect.Height() + 1;
	if (height <= wanted || height > automatic + std::max(1.0f, roundf(scale)))
		return;

	const float extra = height - wanted;
	rect.top += floorf(extra / 2);
	rect.bottom -= ceilf(extra / 2);
}


/*!	A flat face inside the outline, which the frame has already drawn. */
void
DanoControlLook::_DrawFace(BView* view, BRect& rect, const rgb_color& base,
	uint32 flags, uint32 borders)
{
	if (!rect.IsValid())
		return;

	if (is_flat(flags)) {
		_DrawFrame(view, rect, base, base, base, base, borders);
		view->SetHighColor(base);
		view->FillRect(rect);
		return;
	}

	view->SetHighColor(face_color(flags));
	view->FillRect(rect);
	inset_by_borders(rect, client_ui_unit(), borders);
}


/*!	An outlined triangle centred in \a rect, set pixel by pixel so that it stays
	crisp and free of the colour fringes subpixel anti-aliasing would give it.
*/
void
DanoControlLook::_DrawTriangle(BView* view, BRect rect, uint32 direction,
	const rgb_color& outline, const rgb_color& fill)
{
	// drawn at its 100% size for the rect, each pixel a block of the scale's
	// whole pixels
	const int32 u = (int32)client_ui_unit();
	const bool horizontal = direction == B_LEFT_ARROW
		|| direction == B_RIGHT_ARROW;
	const float across = floorf(((horizontal ? rect.Height() : rect.Width())
		+ 1) / u);
	const float along = floorf(((horizontal ? rect.Width() : rect.Height())
		+ 1) / u);

	int32 length = (int32)std::min(across * 0.85f, along * 1.6f);
	if (length % 2 == 0)
		length--;
	length = std::max(length, (int32)5);
	const int32 depth = (int32)std::max(3.0f,
		std::min(roundf(length * 0.75f), along - 2));

	const int32 originAcross = (int32)floorf((horizontal
		? (rect.top + rect.bottom + 1 - u)
		: (rect.left + rect.right + 1 - u)) / 2) - length / 2 * u;
	const int32 originAlong = (int32)floorf((horizontal
		? (rect.left + rect.right + 1 - u)
		: (rect.top + rect.bottom + 1 - u)) / 2) - depth / 2 * u;

	// extent of each column across the base, from base to tip
	int32 extent[length];
	const float middle = (length - 1) / 2.0f;
	for (int32 k = 0; k < length; k++) {
		extent[k] = std::max((int32)1, (int32)roundf(depth
			* (1 - fabsf(k - middle) / (middle + 0.5f))));
	}

	view->PushState();
	view->SetDrawingMode(B_OP_COPY);

	for (int32 k = 0; k < length; k++) {
		for (int32 j = 0; j < extent[k]; j++) {
			const bool edge = j == 0 || j == extent[k] - 1 || k == 0
				|| k == length - 1 || extent[k - 1] <= j
				|| extent[k + 1] <= j;

			// j runs from the base towards the point
			int32 x, y;
			const int32 a = originAcross + k * u;
			switch (direction) {
				case B_RIGHT_ARROW:
					x = originAlong + j * u;
					y = a;
					break;
				case B_LEFT_ARROW:
					x = originAlong + (depth - 1 - j) * u;
					y = a;
					break;
				case B_UP_ARROW:
					x = a;
					y = originAlong + (depth - 1 - j) * u;
					break;
				case B_DOWN_ARROW:
				default:
					x = a;
					y = originAlong + j * u;
					break;
			}
			block(view, x, y, u, edge ? outline : fill);
		}
	}

	view->PopState();
}


/*!	A tab sweeps out at the bottom: a white line up its left and along its top,
	a dark one down its right. All of them are the same height, and an active
	tab just leaves out the white line along its bottom, opening into the page.
*/
void
DanoControlLook::_DrawTab(BView* view, BRect& rect, const rgb_color& base,
	uint32 flags, bool active)
{
	rect.left = floorf(rect.left);
	rect.right = floorf(rect.right);
	rect.top = floorf(rect.top);
	rect.bottom = floorf(rect.bottom);

	view->PushState();
	view->ClipToRect(rect);

	view->SetHighColor(base);
	view->FillRect(rect);

	const bool disabled = (flags & B_DISABLED) != 0;
	const rgb_color light = disabled ? mix(kWhite, base, 0.5f) : kWhite;
	const rgb_color dark = disabled ? mix(kTabDark, base, 0.5f) : kTabDark;

	// each pixel at 100% a block u pixels square, counted in from the
	// edges; its top is two rows below the rect's
	const float u = client_ui_unit();
	const PixelGrid g(rect, u);

	// the page's top edge
	if (!active) {
		view->SetHighColor(light);
		view->FillRect(BRect(g.Left(0), g.BottomStart(0), g.Right(0),
			g.Bottom(0)));
	}

	// up the left side, along the top
	view->SetHighColor(light);
	view->FillRect(BRect(g.Left(0), g.BottomStart(0), g.LeftEnd(1),
		g.Bottom(0)));
	view->FillRect(BRect(g.Left(2), g.BottomStart(1), g.LeftEnd(2),
		g.Bottom(1)));
	view->FillRect(BRect(g.Left(3), g.BottomStart(3), g.LeftEnd(3),
		g.Bottom(2)));
	view->FillRect(BRect(g.Left(4), g.Top(6), g.LeftEnd(4), g.Bottom(4)));
	view->FillRect(BRect(g.Left(5), g.Top(4), g.LeftEnd(5), g.TopEnd(5)));
	view->FillRect(BRect(g.Left(6), g.Top(3), g.LeftEnd(7), g.TopEnd(3)));
	view->FillRect(BRect(g.Left(8), g.Top(2), g.Right(8), g.TopEnd(2)));

	// down the right side
	view->SetHighColor(light);
	view->FillRect(BRect(g.RightStart(7), g.Top(3), g.Right(6), g.TopEnd(3)));
	view->SetHighColor(dark);
	view->FillRect(BRect(g.RightStart(5), g.Top(4), g.Right(5), g.TopEnd(5)));
	view->FillRect(BRect(g.RightStart(4), g.Top(6), g.Right(4), g.Bottom(4)));
	view->FillRect(BRect(g.RightStart(3), g.BottomStart(3), g.Right(3),
		g.Bottom(2)));
	view->FillRect(BRect(g.RightStart(2), g.BottomStart(1), g.Right(2),
		g.Bottom(1)));
	view->FillRect(BRect(g.RightStart(1), g.BottomStart(0), g.Right(0),
		g.Bottom(0)));

	view->PopState();

	// the same room for the label as Haiku's look leaves
	rect.left += 3 * u;
	rect.right -= 3 * u;
	rect.top += (active ? 3 : 2) * u;
	rect.bottom -= (active ? 1 : 2) * u;
}


}	// namespace BPrivate


extern "C" BControlLook*
instantiate_control_look(image_id id)
{
	return new (std::nothrow) BPrivate::DanoControlLook();
}
